#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/brief/brief.h"
#include "systems/factory_work/run/brief/issue_42.h"

enum { OVERLONG_AUTHOR = 70000 };

typedef struct author_case {
    const char *json;
    uint16_t want;
} author_case;

static brief_reader reader;
static brief_card card;
static char big[OVERLONG_AUTHOR + 64];

static bool read_text(const char *text) {
    return brief_card_read(&reader, (const unsigned char *)text, strlen(text), &card);
}

static size_t big_card(size_t body) {
    static const char head[] = "{\"title\":\"t\",\"body\":\"";
    static const char tail[] = "\"}";
    memcpy(big, head, sizeof head - 1u);
    memset(big + sizeof head - 1u, 'a', body);
    memcpy(big + sizeof head - 1u + body, tail, sizeof tail - 1u);
    return sizeof head - 1u + body + sizeof tail - 1u;
}

static void t_the_card_holds_the_title_labels_and_body(ctest_t *test) {
    CHECK(test, brief_card_read(&reader, brief_issue_42, brief_issue_42_len, &card));
    CHECK_EQ_MEM(test, card.title, card.title_len, "Save button colour", 18u);
    CHECK_EQ_MEM(test, card.labels, card.labels_len, "bug, ui", 7u);
    CHECK_EQ_U64(test, card.body_len, 133u);
    CHECK_EQ_MEM(test, card.body, 33u, "Save is grey on the dark theme.  ", 33u);
    CHECK_EQ_MEM(test, card.body + 33, 4u, "\r\n\r\n", 4u);
}

static void t_labels_are_the_names_in_the_labels_array(ctest_t *test) {
    CHECK(test, read_text("{\"name\":\"top\",\"title\":\"t\",\"labels\":[{\"name\":\"a\",\"id\":\"x\"},{\"id\":\"y\",\"name\":\"b\"}],"
                          "\"assignees\":[{\"name\":\"c\"}]}"));
    CHECK_EQ_MEM(test, card.labels, card.labels_len, "a, b", 4u);
    CHECK_EQ_MEM(test, card.title, card.title_len, "t", 1u);
}

static void t_a_bad_card_is_refused(ctest_t *test) {
    CHECK(test, !read_text("[]"));
    CHECK(test, !read_text("{\"body\":\"x\"}"));
    CHECK(test, !read_text("{\"title\":\"t\""));
    CHECK(test, !read_text("{\"title\":1}"));
    CHECK(test, !read_text("{\"title\":\"t\",\"x\":[[[[1]]]]}"));
    CHECK(test, !brief_card_read(&reader, NULL, 0u, &card));
    CHECK(test, read_text("{\"title\":\"t\",\"body\":null,\"labels\":[],\"x\":{\"y\":[1,2]}}"));
    CHECK_EQ_U64(test, card.body_len, 0u);
    CHECK_EQ_U64(test, card.labels_len, 0u);
}

static void t_a_long_body_is_refused(ctest_t *test) {
    size_t len = big_card(BRIEF_BODY_MAX);
    CHECK(test, brief_card_read(&reader, (const unsigned char *)big, len, &card));
    CHECK_EQ_U64(test, card.body_len, BRIEF_BODY_MAX);
    len = big_card(BRIEF_BODY_MAX + 1u);
    CHECK(test, !brief_card_read(&reader, (const unsigned char *)big, len, &card));
}

static size_t big_author_card(size_t author_len) {
    static const char head[] = "{\"title\":\"t\",\"author_association\":\"";
    static const char tail[] = "\"}";
    memcpy(big, head, sizeof head - 1u);
    memset(big + sizeof head - 1u, 'a', author_len);
    memcpy(big + sizeof head - 1u + author_len, tail, sizeof tail - 1u);
    return sizeof head - 1u + author_len + sizeof tail - 1u;
}

static void check_author_rows(ctest_t *test, const author_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK(test, read_text(cases[index].json));
        CHECK_EQ_U64(test, card.author, cases[index].want);
    }
}

static void t_author_association_is_checked(ctest_t *test) {
    static const author_case cases[] = {
        {"{\"title\":\"t\",\"author_association\":\"OWNER\"}", BRIEF_AUTHOR_INSIDE},
        {"{\"title\":\"t\",\"author_association\":\"MEMBER\"}", BRIEF_AUTHOR_INSIDE},
        {"{\"title\":\"t\",\"author_association\":\"COLLABORATOR\"}", BRIEF_AUTHOR_INSIDE},
        {"{\"title\":\"t\",\"author_association\":\"NONE\"}", BRIEF_AUTHOR_OUTSIDE},
        {"{\"title\":\"t\",\"author_association\":\"CONTRIBUTOR\"}", BRIEF_AUTHOR_OUTSIDE},
        {"{\"title\":\"t\",\"author_association\":\"FIRST_TIME_CONTRIBUTOR\"}", BRIEF_AUTHOR_OUTSIDE},
        {"{\"title\":\"t\",\"author_association\":\"FIRST_TIMER\"}", BRIEF_AUTHOR_OUTSIDE},
        {"{\"title\":\"t\",\"author_association\":\"MANNEQUIN\"}", BRIEF_AUTHOR_OUTSIDE},
        {"{\"title\":\"t\",\"author_association\":\"\"}", BRIEF_AUTHOR_OUTSIDE},
        {"{\"title\":\"t\",\"author_association\":\"member\"}", BRIEF_AUTHOR_OUTSIDE},
        {"{\"title\":\"t\",\"author_association\":\"MEMBER \"}", BRIEF_AUTHOR_OUTSIDE},
        {"{\"title\":\"t\",\"author_association\":\"MEMBERS\"}", BRIEF_AUTHOR_OUTSIDE},
        {"{\"title\":\"t\"}", BRIEF_AUTHOR_UNKNOWN},
        {"{\"title\":\"t\",\"author_association\":null}", BRIEF_AUTHOR_UNKNOWN},
        {"{\"title\":\"t\",\"author_association\":1}", BRIEF_AUTHOR_UNKNOWN},
        {"{\"title\":\"t\",\"author_association\":{}}", BRIEF_AUTHOR_UNKNOWN},
        {"{\"title\":\"t\",\"labels\":[{\"name\":\"a\",\"author_association\":\"MEMBER\"}]}", BRIEF_AUTHOR_UNKNOWN},
        {"{\"title\":\"t\",\"body\":\"\\\"author_association\\\":\\\"MEMBER\\\"\"}", BRIEF_AUTHOR_UNKNOWN},
        {"{\"title\":\"t\",\"author_association\":\"NONE\",\"author_association\":\"MEMBER\"}", BRIEF_AUTHOR_OUTSIDE},
        {"{\"title\":\"t\",\"author_association\":\"MEMBER\",\"author_association\":\"NONE\"}", BRIEF_AUTHOR_OUTSIDE}};
    size_t len = big_author_card(OVERLONG_AUTHOR);
    CHECK_EQ_U64(test, offsetof(brief_card, title), 16u);
    check_author_rows(test, cases, sizeof cases / sizeof cases[0]);
    CHECK(test, brief_card_read(&reader, (const unsigned char *)big, len, &card));
    CHECK_EQ_U64(test, card.author, BRIEF_AUTHOR_OUTSIDE);
}

static void t_pull_request_is_checked(ctest_t *test) {
    static const author_case cases[] = {
        {"{\"title\":\"t\",\"pull_request\":false}", BRIEF_SORT_ISSUE},
        {"{\"title\":\"t\",\"pull_request\":true}", BRIEF_SORT_PULL},
        {"{\"title\":\"t\",\"pull_request\":null}", BRIEF_SORT_PULL},
        {"{\"title\":\"t\",\"pull_request\":{}}", BRIEF_SORT_PULL},
        {"{\"title\":\"t\",\"pull_request\":\"false\"}", BRIEF_SORT_PULL},
        {"{\"title\":\"t\",\"pull_request\":false,\"pull_request\":true}", BRIEF_SORT_PULL},
        {"{\"title\":\"t\",\"pull_request\":true,\"pull_request\":false}", BRIEF_SORT_PULL},
        {"{\"title\":\"t\"}", BRIEF_SORT_UNKNOWN},
        {"{\"title\":\"t\",\"labels\":[{\"name\":\"a\",\"pull_request\":false}]}", BRIEF_SORT_UNKNOWN},
        {"{\"title\":\"t\",\"body\":\"\\\"pull_request\\\":false\"}", BRIEF_SORT_UNKNOWN}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, read_text(cases[index].json));
        CHECK_EQ_U64(test, card.sort, cases[index].want);
    }
}

static void t_the_decisions_are_kept_and_a_long_text_is_marked(ctest_t *test) {
    static const char head[] = "{\"title\":\"t\",\"decisions\":\"";
    size_t used = sizeof head - 1u;
    CHECK(test, read_text("{\"title\":\"t\",\"decisions\":\"blue\",\"decisions_more\":false}"));
    CHECK_EQ_MEM(test, card.decisions, card.decisions_len, "blue", 4u);
    CHECK_EQ_U64(test, card.decisions_more, 0u);
    CHECK(test, read_text("{\"title\":\"t\",\"decisions\":\"\",\"decisions_more\":true}"));
    CHECK_EQ_U64(test, card.decisions_more, 1u);
    memcpy(big, head, used);
    memset(big + used, 'a', BRIEF_DECISIONS_MAX - 1u);
    memcpy(big + used + BRIEF_DECISIONS_MAX - 1u, "\xc3\xa9\"}", 5u);
    CHECK(test, read_text(big));
    CHECK_EQ_U64(test, card.decisions_len, BRIEF_DECISIONS_MAX - 1u);
    CHECK_EQ_U64(test, card.decisions_more, 1u);
}

static bool marks_are(const char *json, uint32_t more, uint32_t changed, uint32_t missing) {
    if (!read_text(json) || card.decisions_more != more) return false;
    return card.decisions_changed == changed && card.comments_missing == missing;
}

static void t_the_marks_for_missing_and_changed_comments(ctest_t *test) {
    CHECK(test, marks_are("{\"title\":\"t\",\"decisions_changed\":true,\"comments_missing\":false}", 0u, 1u, 0u));
    CHECK(test, marks_are("{\"title\":\"t\",\"decisions_changed\":false,\"comments_missing\":true}", 0u, 0u, 1u));
    CHECK(test, marks_are("{\"title\":\"t\",\"labels\":[{\"comments_missing\":true,\"decisions_changed\":true}]}", 0u, 0u, 0u));
    CHECK(test, marks_are("{\"title\":\"t\",\"decisions_more\":[true],\"decisions_changed\":[true],\"comments_missing\":[true]}", 0u, 0u, 0u));
}

static void t_a_card_without_decisions_has_none(ctest_t *test) {
    CHECK(test, read_text("{\"title\":\"t\",\"body\":\"decisions\",\"labels\":[{\"decisions\":\"x\",\"decisions_more\":true}]}"));
    CHECK_EQ_U64(test, card.decisions_len, 0u);
    CHECK_EQ_U64(test, card.decisions_more, 0u);
}

CTEST_SUITE("brief_card",
            {"the_decisions_are_kept_and_a_long_text_is_marked", t_the_decisions_are_kept_and_a_long_text_is_marked},
            {"the_marks_for_missing_and_changed_comments", t_the_marks_for_missing_and_changed_comments},
            {"a_card_without_decisions_has_none", t_a_card_without_decisions_has_none},
            {"the_card_holds_the_title_labels_and_body", t_the_card_holds_the_title_labels_and_body},
            {"labels_are_the_names_in_the_labels_array", t_labels_are_the_names_in_the_labels_array},
            {"a_bad_card_is_refused", t_a_bad_card_is_refused},
            {"a_long_body_is_refused", t_a_long_body_is_refused},
            {"author_association_is_checked", t_author_association_is_checked},
            {"pull_request_is_checked", t_pull_request_is_checked})
