#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posts/tests/posts_rows_kit.h"

enum { POSTS_YEAR_EVENTS = 312, POSTS_YEAR_STEP_S = 28 * 3600, POSTS_YEAR_LEAD_S = 29 * 86400, POSTS_YEAR_OPEN = 24,
       POSTS_YEAR_OLD_FIRST = 10000 };

static const int64_t POSTS_YEAR_START_S = 1800000000;

static posts_state posts_year_other;

static int64_t posts_year_start(uint32_t number) {
    return POSTS_YEAR_START_S + POSTS_YEAR_LEAD_S + (int64_t)number * POSTS_YEAR_STEP_S;
}

static bool posts_year_has_post(uint32_t number) {
    return number % 3u != 0;
}

static bool posts_year_approve(uint32_t number) {
    posts_approve_req approve = test_approve_req(number, 1, 7, 0);
    return test_fold_fixed(EDITORIAL_POST_APPROVED, &approve.fact, sizeof approve.fact, number);
}

static bool posts_year_old_images(uint32_t number, int64_t now_utc) {
    for (uint32_t extra = 0; extra < 3; extra++) {
        if (!posts_rows_image_at(POSTS_YEAR_OLD_FIRST + number * 3u + extra, now_utc)) return false;
    }
    return true;
}

static bool posts_year_announce(uint32_t number) {
    int64_t start_utc = posts_year_start(number);
    int64_t now_utc = start_utc - POSTS_YEAR_LEAD_S;
    if (!posts_rows_event_at(number, start_utc + 7200, now_utc)) return false;
    if (!posts_rows_image_at(number, now_utc) || !posts_year_old_images(number, now_utc)) return false;
    if (!posts_year_has_post(number)) return true;
    return posts_rows_post(number, number, start_utc) && posts_year_approve(number);
}

static bool posts_year_schedule(uint32_t number) {
    posts_schedule_req schedule = test_schedule_req(number, 1, POSTS_ACTOR_SYSTEM, posts_year_start(number) - 86400);
    editorial_post_scheduled scheduled;
    editorial_rejected rejected;
    if (!posts_year_has_post(number)) return true;
    if (!posts_schedule(&test_state, &schedule, &scheduled, &rejected)) return false;
    return test_fold_fixed(EDITORIAL_POST_SCHEDULED, &scheduled, sizeof scheduled, number);
}

static void posts_year_run(ctest_t *test) {
    test_reset();
    for (uint32_t number = 1; number <= POSTS_YEAR_EVENTS; number++) {
        CHECK(test, posts_year_announce(number));
        CHECK_EQ_U64(test, posts_rows_held(number > 24 ? number - 24 : 1, number), number > 24 ? 25 : number);
        if (number > POSTS_YEAR_OPEN) CHECK(test, posts_year_schedule(number - POSTS_YEAR_OPEN));
    }
    CHECK_EQ_U64(test, test_state.unapplied, 0);
}

static void t_posts_year_keeps_every_upcoming_row_beside_old_images(ctest_t *test) {
    posts_year_run(test);
    posts_year_other = test_state;
    posts_year_run(test);
    CHECK_EQ_I64(test, memcmp(&test_state, &posts_year_other, sizeof test_state), 0);
}

CTEST_SUITE("posts_year",
            {"keeps_every_upcoming_row_beside_old_images", t_posts_year_keeps_every_upcoming_row_beside_old_images})
