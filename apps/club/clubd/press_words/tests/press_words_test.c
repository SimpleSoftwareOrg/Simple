#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/press_words/press_words.h"
#include "ctest/ctest.h"
#include "systems/front/system/front_press.h"

typedef struct words_end {
    press_status status;
    const char *words;
} words_end;

static void words_check(ctest_t *test, uint16_t family, uint16_t action, const words_end *ends) {
    const core_str_t none = {NULL, 0};
    for (uint32_t index = 0; ends[index].words != NULL; index++) {
        CHECK_EQ_STR(test, press_words(family, action, ends[index].status, none), ends[index].words);
    }
}

static void t_words_of_the_read_button(ctest_t *test) {
    static const words_end ends[] = {
        {PRESS_STATUS_DONE, "Marked as read."},
        {PRESS_STATUS_REFUSED, "Not marked as read. Look at the article to see why."},
        {PRESS_STATUS_WAITS, "On its way. Look at the article."},
        {PRESS_STATUS_OPEN, "Still at work. Wait a moment."},
        {PRESS_STATUS_NOT_KNOWN, "Not known whether it was done. Look at the article."},
        {PRESS_STATUS_UNKNOWN, "Not known whether it was done. Look at the article."},
        {PRESS_STATUS_UNKNOWN, NULL}};
    words_check(test, FRONT_PRESS_KNOWHOW, FRONT_PRESS_KNOWHOW_READ, ends);
}

static void t_words_of_approve(ctest_t *test) {
    static const words_end ends[] = {
        {PRESS_STATUS_DONE, "Approved. What happens next stands beside the post."},
        {PRESS_STATUS_REFUSED, "Not approved. Look at the post to see why."},
        {PRESS_STATUS_WAITS, "On its way. Look at the post."},
        {PRESS_STATUS_NOT_KNOWN, "Not known whether it was done. Look at the post."},
        {PRESS_STATUS_UNKNOWN, NULL}};
    words_check(test, FRONT_PRESS_POSTING, FRONT_PRESS_POSTING_APPROVE, ends);
}

typedef struct plain_case {
    uint16_t family;
    uint16_t action;
    const char *plain;
} plain_case;

static void check_plain(ctest_t *test, const plain_case *item) {
    static const char unknown[] = "Refused: something nobody has written yet, with secret words.";
    static const char cut[] = "Refused: only an act";
    const core_str_t texts[] = {{NULL, 0}, {"", 0}, core_str_from_cstr(unknown), {cut, sizeof cut - 1u}, {"Not approved: the eve", 21},
                                {"Not planned: the eve", 20}};
    for (uint32_t index = 0; index < sizeof texts / sizeof texts[0]; index++) {
        CHECK_EQ_STR(test, press_words(item->family, item->action, PRESS_STATUS_REFUSED, texts[index]), item->plain);
    }
}

static void t_words_of_a_refusal_without_an_entry(ctest_t *test) {
    static const plain_case cases[] = {
        {FRONT_PRESS_KNOWHOW, FRONT_PRESS_KNOWHOW_READ, "Not marked as read. Look at the article to see why."},
        {FRONT_PRESS_POSTING, FRONT_PRESS_POSTING_APPROVE, "Not approved. Look at the post to see why."},
        {FRONT_PRESS_POSTING, FRONT_PRESS_POSTING_SCHEDULE, "Not planned. Look at the post to see why."},
        {FRONT_PRESS_NOTIFICATIONS, FRONT_PRESS_NOTIFICATIONS_DONE, "Not marked. Look at the notice to see why."},
        {9, 9, "It was refused. Load the page again."}};
    CHECK_EQ_U64(test, sizeof cases / sizeof cases[0], FRONT_PRESS_RULES + 1u);
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) check_plain(test, &cases[index]);
}

static void t_words_of_every_action_of_the_table(ctest_t *test) {
    const core_str_t none = {NULL, 0};
    for (uint32_t index = 0; index < FRONT_PRESS_RULES; index++) {
        const front_press_name *name = &front_press_names[index];
        const char *done = press_words(name->family, name->action, PRESS_STATUS_DONE, none);
        CHECK(test, strcmp(done, press_words(0, 0, PRESS_STATUS_DONE, none)) != 0);
        CHECK(test, strstr(done, "Done") == NULL && strstr(done, "sent") == NULL);
        CHECK(test, strstr(done, name->tool) == NULL);
    }
}

CTEST_SUITE("press_words",
            {"the_read_button_has_its_words", t_words_of_the_read_button},
            {"approve_has_its_words", t_words_of_approve},
            {"a_refusal_without_an_entry_gets_the_plain_sentence", t_words_of_a_refusal_without_an_entry},
            {"every_action_of_the_table_has_its_own_words", t_words_of_every_action_of_the_table})
