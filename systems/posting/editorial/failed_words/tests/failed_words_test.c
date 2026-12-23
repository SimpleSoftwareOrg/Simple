#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/failed_words/failed_words.h"

static char failed_room[256];

static const char *failed_says(failed_words_case item) {
    posting_view_buf buf = {.data = failed_room, .cap = sizeof failed_room - 1u};
    memset(failed_room, 0, sizeof failed_room);
    failed_words_why(&buf, &item);
    return failed_room;
}

static void t_failed_words_repeat_what_was_told(ctest_t *test) {
    failed_words_case item = {.told = {"the picture is too large", 24}, .http_status = 400, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    CHECK_EQ_STR(test, failed_says(item), "the picture is too large");
}

static void t_failed_words_fall_back_to_who_and_status(ctest_t *test) {
    failed_words_case item = {.http_status = 422, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    CHECK_EQ_STR(test, failed_says(item), "the platform refused it with status 422");
    item.http_status = 0;
    CHECK_EQ_STR(test, failed_says(item), "it was refused, no reason was given");
    item.actor = EDITORIAL_PUB_ACTOR_WORKER;
    CHECK_EQ_STR(test, failed_says(item), "the desk run ended without posting it");
    item.actor = EDITORIAL_PUB_ACTOR_PERSON;
    CHECK_EQ_STR(test, failed_says(item), "a person reported that it was not posted");
}

static void t_failed_words_tell_a_way_that_works_from_each_state(ctest_t *test) {
    CHECK_EQ_STR(test, failed_words_action(EDITORIAL_POST_SCHEDULED_STATE), "withdraw");
    CHECK(test, strstr(failed_words_do(EDITORIAL_POST_SCHEDULED_STATE), "withdraw it, call edit, approve it and schedule it again") != NULL);
    CHECK_EQ_STR(test, failed_words_action(EDITORIAL_POST_DRAFT), "approve");
    CHECK_EQ_STR(test, failed_words_action(EDITORIAL_POST_APPROVED_STATE), "schedule");
    CHECK_EQ_STR(test, failed_words_action(EDITORIAL_POST_STALE_STATE), "edit");
    CHECK(test, strstr(failed_words_do(EDITORIAL_POST_DRAFT), "approve it and schedule it again") != NULL);
}

CTEST_SUITE("failed_words",
            {"repeat_what_was_told", t_failed_words_repeat_what_was_told},
            {"fall_back_to_who_and_status", t_failed_words_fall_back_to_who_and_status},
            {"tell_a_way_that_works_from_each_state", t_failed_words_tell_a_way_that_works_from_each_state})
