#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_plans/posting_plans.h"

static posting_plans plans_book;

static uint8_t plans_post[EDITORIAL_ID_BYTES];

static const uint8_t *plans_id(uint32_t number) {
    memset(plans_post, 0, sizeof plans_post);
    memcpy(plans_post, &number, sizeof number);
    plans_post[15] = 1;
    return plans_post;
}

static void plans_write(uint32_t number, int64_t start_utc) {
    editorial_post_drafted event = {.event_start_utc = start_utc, .revision = 1u, .channel = 3};
    memcpy(event.post_id, plans_id(number), EDITORIAL_ID_BYTES);
    posting_plans_drafted(&plans_book, &event);
}

static void plans_plan(uint32_t number, int64_t start_utc, int64_t due_utc) {
    editorial_post_scheduled event = {.due_utc = due_utc, .revision = 1u, .channel = 3};
    plans_write(number, start_utc);
    memcpy(event.post_id, plans_id(number), EDITORIAL_ID_BYTES);
    posting_plans_scheduled(&plans_book, &event);
}

static bool plans_loses(uint32_t number) {
    return posting_plans_lose(&plans_book, plans_id(number)) != NULL;
}

static void t_plans_keep_the_time_and_the_approved_start(ctest_t *test) {
    const posting_plan *lost;
    memset(&plans_book, 0, sizeof plans_book);
    plans_plan(1, 500, 100);
    CHECK(test, posting_plans_lost(&plans_book, plans_id(1)) == NULL);
    CHECK(test, plans_loses(1));
    plans_write(1, 700);
    lost = posting_plans_lost(&plans_book, plans_id(1));
    CHECK(test, lost != NULL);
    if (lost == NULL) return;
    CHECK_EQ_I64(test, lost->due_utc, 100);
    CHECK_EQ_I64(test, lost->approved_start_utc, 500);
    CHECK_EQ_I64(test, lost->start_utc, 700);
    CHECK_EQ_U64(test, lost->channel, 3);
}

static void t_plans_are_lost_once_until_the_next_time(ctest_t *test) {
    memset(&plans_book, 0, sizeof plans_book);
    plans_plan(1, 500, 100);
    CHECK(test, plans_loses(1));
    CHECK(test, !plans_loses(1));
    plans_plan(1, 700, 200);
    CHECK(test, posting_plans_lost(&plans_book, plans_id(1)) == NULL);
    CHECK(test, plans_loses(1));
}

static void t_plans_without_a_time_are_not_lost(ctest_t *test) {
    memset(&plans_book, 0, sizeof plans_book);
    CHECK(test, !plans_loses(1));
    plans_write(1, 500);
    CHECK(test, !plans_loses(1));
    plans_plan(1, 500, 100);
    posting_plans_ended(&plans_book, plans_id(1));
    CHECK(test, !plans_loses(1));
}

static void t_plans_end_when_the_message_is_live(ctest_t *test) {
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {9};
    memset(&plans_book, 0, sizeof plans_book);
    plans_plan(1, 500, 100);
    plans_plan(2, 500, 100);
    posting_plans_went_out(&plans_book, plans_id(1), pub_id);
    CHECK(test, posting_plans_is_live(&plans_book, pub_id) != NULL);
    CHECK(test, posting_plans_is_live(&plans_book, pub_id) == NULL);
    CHECK(test, !plans_loses(1));
    CHECK(test, plans_loses(2));
}

static void t_plans_are_found_by_what_went_out(ctest_t *test) {
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {9};
    memset(&plans_book, 0, sizeof plans_book);
    plans_plan(1, 500, 100);
    CHECK(test, posting_plans_out(&plans_book, pub_id) == NULL);
    posting_plans_went_out(&plans_book, plans_id(1), pub_id);
    CHECK(test, posting_plans_out(&plans_book, pub_id) == &plans_book.rows[0]);
    CHECK(test, posting_plans_of(&plans_book, plans_id(1)) == &plans_book.rows[0]);
    CHECK(test, posting_plans_of(&plans_book, plans_id(2)) == NULL);
    posting_plans_ended(&plans_book, plans_id(1));
    CHECK(test, posting_plans_out(&plans_book, pub_id) == NULL);
}

static void t_plans_have_room_for_every_post(ctest_t *test) {
    memset(&plans_book, 0, sizeof plans_book);
    for (uint32_t number = 1; number <= POSTING_PLANS_CAP; number++) plans_plan(number, 500, 100);
    CHECK_EQ_U64(test, plans_book.refused, 0);
    CHECK(test, plans_loses(POSTING_PLANS_CAP));
    plans_write(POSTING_PLANS_CAP + 1u, 500);
    CHECK_EQ_U64(test, plans_book.count, POSTING_PLANS_CAP);
    CHECK_EQ_U64(test, plans_book.refused, 1);
    CHECK(test, !plans_loses(POSTING_PLANS_CAP + 1u));
}

CTEST_SUITE("posting_plans",
            {"keep_the_time_and_the_approved_start", t_plans_keep_the_time_and_the_approved_start},
            {"are_lost_once_until_the_next_time", t_plans_are_lost_once_until_the_next_time},
            {"without_a_time_are_not_lost", t_plans_without_a_time_are_not_lost},
            {"end_when_the_message_is_live", t_plans_end_when_the_message_is_live},
            {"are_found_by_what_went_out", t_plans_are_found_by_what_went_out},
            {"have_room_for_every_post", t_plans_have_room_for_every_post})
