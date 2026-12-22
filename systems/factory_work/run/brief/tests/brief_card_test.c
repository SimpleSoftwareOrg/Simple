#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/brief/brief.h"
#include "systems/factory_work/run/brief/issue_42.h"

static brief_reader reader;
static brief_card card;
static char big[BRIEF_BODY_MAX + 64];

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

CTEST_SUITE("brief_card",
            {"the_card_holds_the_title_labels_and_body", t_the_card_holds_the_title_labels_and_body},
            {"labels_are_the_names_in_the_labels_array", t_labels_are_the_names_in_the_labels_array},
            {"a_bad_card_is_refused", t_a_bad_card_is_refused},
            {"a_long_body_is_refused", t_a_long_body_is_refused})
