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
        {PRESS_STATUS_REFUSED, "Not marked as read. The article itself says why."},
        {PRESS_STATUS_WAITS, "On its way. Look at the article."},
        {PRESS_STATUS_OPEN, "Still at work. Wait a moment."},
        {PRESS_STATUS_NOT_KNOWN, "Not known whether it was done. Look at the article."},
        {PRESS_STATUS_UNKNOWN, "Not known whether it was done. Look at the article."},
        {PRESS_STATUS_UNKNOWN, NULL}};
    words_check(test, FRONT_PRESS_KNOWHOW, FRONT_PRESS_KNOWHOW_READ, ends);
}

static void t_words_of_approve(ctest_t *test) {
    static const words_end ends[] = {
        {PRESS_STATUS_DONE, "Approved. When it goes out stands beside the post."},
        {PRESS_STATUS_REFUSED, "Not approved. The post itself says why."},
        {PRESS_STATUS_WAITS, "On its way. Look at the post."},
        {PRESS_STATUS_NOT_KNOWN, "Not known whether it was done. Look at the post."},
        {PRESS_STATUS_UNKNOWN, NULL}};
    words_check(test, FRONT_PRESS_POSTING, FRONT_PRESS_POSTING_APPROVE, ends);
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
    CHECK_EQ_STR(test, press_words(9, 9, PRESS_STATUS_REFUSED, none), "It was refused. Load the page again.");
}

CTEST_SUITE("press_words",
            {"the_read_button_has_its_words", t_words_of_the_read_button},
            {"approve_has_its_words", t_words_of_approve},
            {"every_action_of_the_table_has_its_own_words", t_words_of_every_action_of_the_table})
