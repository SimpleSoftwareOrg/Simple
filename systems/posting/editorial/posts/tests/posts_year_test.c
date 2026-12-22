#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posts/tests/posts_helpers.h"
#include "systems/posting/foreign/posting_foreign.h"

enum { POSTS_YEAR_EVENTS = 312, POSTS_YEAR_STEP_S = 28 * 3600, POSTS_YEAR_LEAD_S = 29 * 86400, POSTS_YEAR_OPEN = 24 };

static const int64_t POSTS_YEAR_START_S = 1800000000;

static posts_state posts_year_other;
static posts_draft_req posts_year_draft;
static calendar_image_row posts_year_row;
static unsigned char posts_year_room[sizeof(calendar_event_images_set) + sizeof(calendar_image_row)];

static int64_t posts_year_start(uint32_t number) {
    return POSTS_YEAR_START_S + POSTS_YEAR_LEAD_S + (int64_t)number * POSTS_YEAR_STEP_S;
}

static bool posts_year_image(uint32_t number) {
    static const char url[] = "https://media.club.example/e/one.jpg";
    calendar_event_images_set event = {.count = 1};
    ev_head head = {.len = sizeof posts_year_room, .kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, .seq = 1};
    head.time_us = (posts_year_start(number) - POSTS_YEAR_LEAD_S) * 1000000;
    test_make_id(event.event_id, 0xE0, number);
    posts_year_row = (calendar_image_row){.order = 1, .var_len = 6, .url_len = sizeof url - 1u};
    memcpy(posts_year_row.variant, "square", 6);
    memcpy(posts_year_row.url, url, sizeof url - 1u);
    memcpy(posts_year_room, &event, sizeof event);
    memcpy(posts_year_room + sizeof event, &posts_year_row, sizeof posts_year_row);
    return posts_fold(&test_state, &head, posts_year_room);
}

static bool posts_year_approve(uint32_t number) {
    posts_approve_req approve = test_approve_req(number, 1, 7, 0);
    return test_fold_fixed(EDITORIAL_POST_APPROVED, &approve.fact, sizeof approve.fact, number);
}

static bool posts_year_announce(uint32_t number) {
    if (!posts_year_image(number)) return false;
    posts_year_draft = test_draft_req(number, 1, POSTS_ACTOR_SYSTEM, "Evening");
    posts_year_draft.fact.event_start_utc = posts_year_start(number);
    return test_fold_draft(&posts_year_draft, 1000, number) && posts_year_approve(number);
}

static bool posts_year_schedule(uint32_t number) {
    posts_schedule_req schedule = test_schedule_req(number, 1, POSTS_ACTOR_SYSTEM, posts_year_start(number) - 86400);
    editorial_post_scheduled scheduled;
    editorial_rejected rejected;
    if (!posts_schedule(&test_state, &schedule, &scheduled, &rejected)) return false;
    return test_fold_fixed(EDITORIAL_POST_SCHEDULED, &scheduled, sizeof scheduled, number);
}

static void posts_year_run(ctest_t *test) {
    test_reset();
    for (uint32_t number = 1; number <= POSTS_YEAR_EVENTS; number++) {
        CHECK(test, posts_year_announce(number));
        if (number > POSTS_YEAR_OPEN) CHECK(test, posts_year_schedule(number - POSTS_YEAR_OPEN));
    }
    CHECK_EQ_U64(test, test_state.unapplied, 0);
}

static void t_posts_year_schedules_every_approved_post_with_its_image(ctest_t *test) {
    posts_year_run(test);
    posts_year_other = test_state;
    posts_year_run(test);
    CHECK_EQ_I64(test, memcmp(&test_state, &posts_year_other, sizeof test_state), 0);
}

CTEST_SUITE("posts_year",
            {"schedules_every_approved_post_with_its_image", t_posts_year_schedules_every_approved_post_with_its_image})
