#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posts/tests/posts_helpers.h"
#include "systems/posting/foreign/posting_foreign.h"

enum { POSTS_EVICT_HISTORY = 210, POSTS_EVICT_COMING = POSTS_EVICT_HISTORY - 9, POSTS_EVICT_MIX = POSTS_EVICT_HISTORY + 1 };

static const int64_t POSTS_EVICT_NOW_S = 1700000000;
static const int64_t POSTS_EVICT_PAST_S = 1699990000;
static const int64_t POSTS_EVICT_AHEAD_S = 1700010000;

static posts_state posts_evict_other;
static posts_draft_req posts_evict_draft;
static unsigned char posts_evict_room[sizeof(calendar_event_images_set) + sizeof(calendar_image_row)];
static calendar_image_row posts_evict_row;

static bool posts_evict_image_at(uint32_t number, int64_t time_us) {
    static const char url[] = "https://media.club.example/e/one.jpg";
    calendar_event_images_set event = {.count = 1};
    ev_head head = {.len = sizeof posts_evict_room, .kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, .seq = 1,
                    .time_us = time_us};
    test_make_id(event.event_id, 0xE0, number);
    posts_evict_row = (calendar_image_row){.order = 1, .var_len = 6, .url_len = sizeof url - 1u};
    memcpy(posts_evict_row.variant, "square", 6);
    memcpy(posts_evict_row.url, url, sizeof url - 1u);
    memcpy(posts_evict_room, &event, sizeof event);
    memcpy(posts_evict_room + sizeof event, &posts_evict_row, sizeof posts_evict_row);
    return posts_fold(&test_state, &head, posts_evict_room);
}

static bool posts_evict_image(uint32_t number) {
    return posts_evict_image_at(number, POSTS_EVICT_NOW_S * 1000000);
}

static bool posts_evict_post(uint32_t post_number, uint32_t event_number, int64_t start_utc) {
    posts_evict_draft = test_draft_req(post_number, 1, POSTS_ACTOR_SYSTEM, "Evening");
    test_make_id(posts_evict_draft.fact.event_id, 0xE0, event_number);
    posts_evict_draft.fact.event_start_utc = start_utc;
    return test_fold_draft(&posts_evict_draft, 1000, post_number);
}

static bool posts_evict_holds(uint32_t number) {
    uint8_t event_id[16];
    test_make_id(event_id, 0xE0, number);
    for (uint32_t row = 0; row < POSTS_EVENTS_CAP; row++) {
        if (test_state.events[row].used != 0 && memcmp(test_state.events[row].event_id, event_id, 16) == 0) return true;
    }
    return false;
}

static uint32_t posts_evict_held(uint32_t first, uint32_t last) {
    uint32_t held = 0;
    for (uint32_t number = first; number <= last; number++) {
        if (posts_evict_holds(number)) held += 1u;
    }
    return held;
}

static bool posts_evict_fill(int64_t start_utc) {
    test_reset();
    for (uint32_t number = 1; number <= POSTS_EVENTS_CAP; number++) {
        if (!posts_evict_image(number) || !posts_evict_post(number, number, start_utc)) return false;
    }
    return true;
}

static void t_posts_evict_row_of_ended_event_makes_room(ctest_t *test) {
    CHECK(test, posts_evict_fill(POSTS_EVICT_PAST_S));
    CHECK(test, posts_evict_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, posts_evict_image(POSTS_EVENTS_CAP + 2));
    CHECK_EQ_U64(test, posts_evict_held(1, 2), 0);
    CHECK_EQ_U64(test, posts_evict_held(3, POSTS_EVENTS_CAP + 2), POSTS_EVENTS_CAP);
}

static void t_posts_evict_rows_of_upcoming_events_all_stay(ctest_t *test) {
    CHECK(test, posts_evict_fill(POSTS_EVICT_AHEAD_S));
    CHECK(test, posts_evict_post(POSTS_EVENTS_CAP + 1, POSTS_EVENTS_CAP + 1, POSTS_EVICT_PAST_S));
    posts_evict_other = test_state;
    CHECK(test, !posts_evict_image(POSTS_EVENTS_CAP + 1));
    posts_evict_other.unapplied += 1u;
    posts_evict_other.times = test_state.times;
    CHECK_EQ_I64(test, memcmp(&test_state, &posts_evict_other, sizeof test_state), 0);
}

static void posts_evict_check_state(ctest_t *test, uint8_t post_state, bool stays) {
    test_reset();
    for (uint32_t number = 1; number <= POSTS_EVENTS_CAP; number++) {
        CHECK(test, posts_evict_image(number));
        CHECK(test, test_seed_state(number, number == 9 ? post_state : EDITORIAL_POST_DRAFT, 1000, number));
    }
    CHECK(test, posts_evict_image(POSTS_EVENTS_CAP + 1) != stays);
    CHECK(test, posts_evict_holds(9) == stays);
    CHECK_EQ_U64(test, posts_evict_held(1, POSTS_EVENTS_CAP + 1), POSTS_EVENTS_CAP);
}

static void t_posts_evict_withdrawn_or_rejected_post_frees_row(ctest_t *test) {
    posts_evict_check_state(test, EDITORIAL_POST_REJECTED_STATE, false);
    posts_evict_check_state(test, EDITORIAL_POST_WITHDRAWN_STATE, false);
}

static void t_posts_evict_open_post_of_upcoming_event_keeps_row(ctest_t *test) {
    posts_evict_check_state(test, EDITORIAL_POST_DRAFT, true);
    posts_evict_check_state(test, EDITORIAL_POST_STALE_STATE, true);
    posts_evict_check_state(test, EDITORIAL_POST_APPROVED_STATE, true);
    posts_evict_check_state(test, EDITORIAL_POST_SCHEDULED_STATE, true);
}

static void t_posts_evict_one_open_post_keeps_row(ctest_t *test) {
    CHECK(test, posts_evict_fill(POSTS_EVICT_PAST_S));
    CHECK(test, posts_evict_post(POSTS_EVENTS_CAP + 1, 1, POSTS_EVICT_AHEAD_S));
    CHECK(test, posts_evict_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, posts_evict_holds(1));
    CHECK(test, !posts_evict_holds(2));
}

static void t_posts_evict_finished_row_goes_before_older_row_without_posts(ctest_t *test) {
    test_reset();
    for (uint32_t number = 1; number <= POSTS_EVENTS_CAP; number++) CHECK(test, posts_evict_image(number));
    CHECK(test, posts_evict_post(1, 30, POSTS_EVICT_PAST_S));
    CHECK(test, posts_evict_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, !posts_evict_holds(30));
    CHECK_EQ_U64(test, posts_evict_held(1, POSTS_EVENTS_CAP + 1), POSTS_EVENTS_CAP);
    CHECK(test, posts_evict_image(POSTS_EVENTS_CAP + 2));
    CHECK(test, !posts_evict_holds(1));
}

static void t_posts_evict_equal_starts_go_in_arrival_order(ctest_t *test) {
    CHECK(test, posts_evict_fill(POSTS_EVICT_PAST_S));
    CHECK(test, posts_evict_image(1));
    CHECK(test, posts_evict_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, posts_evict_holds(1));
    CHECK(test, !posts_evict_holds(2));
}

static void t_posts_evict_event_starting_at_fold_time_stays(ctest_t *test) {
    CHECK(test, posts_evict_fill(POSTS_EVICT_NOW_S));
    CHECK(test, !posts_evict_image(POSTS_EVENTS_CAP + 1));
    CHECK_EQ_U64(test, posts_evict_held(1, POSTS_EVENTS_CAP), POSTS_EVENTS_CAP);
    CHECK(test, posts_evict_image_at(POSTS_EVENTS_CAP + 1, (POSTS_EVICT_NOW_S + 1) * 1000000));
    CHECK(test, !posts_evict_holds(1));
}

static void t_posts_evict_extreme_times(ctest_t *test) {
    CHECK(test, posts_evict_fill(INT64_MIN));
    CHECK(test, !posts_evict_image_at(POSTS_EVENTS_CAP + 1, INT64_MIN));
    CHECK(test, posts_evict_holds(1));
    CHECK(test, posts_evict_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, !posts_evict_holds(1));
    CHECK(test, posts_evict_fill(INT64_MAX));
    CHECK(test, !posts_evict_image_at(POSTS_EVENTS_CAP + 1, INT64_MAX));
    CHECK_EQ_U64(test, posts_evict_held(1, POSTS_EVENTS_CAP), POSTS_EVENTS_CAP);
}

static void t_posts_evict_hash_of_evicted_post_matches_its_images(ctest_t *test) {
    uint8_t post_id[16];
    uint8_t before[32];
    uint8_t after[32];
    CHECK(test, posts_evict_fill(POSTS_EVICT_PAST_S));
    test_make_id(post_id, 0xA0, 1);
    CHECK(test, posts_post_content_hash(&test_state, post_id, before));
    CHECK(test, posts_evict_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, posts_post_content_hash(&test_state, post_id, after));
    CHECK(test, memcmp(before, after, 32) != 0);
    CHECK_EQ_MEM(test, posts_find(&test_state, post_id)->content_hash, 32, after, 32);
}

static void t_posts_evict_never_happens_with_a_free_row(ctest_t *test) {
    uint8_t event_id[16];
    CHECK(test, posts_evict_fill(POSTS_EVICT_PAST_S));
    for (uint32_t row = 0; row < POSTS_EVENTS_CAP; row++) {
        test_make_id(event_id, 0xE0, row + 1u);
        CHECK_EQ_MEM(test, test_state.events[row].event_id, 16, event_id, 16);
        CHECK_EQ_U64(test, test_state.events[row].order, row + 1u);
    }
}

static bool posts_evict_history(void) {
    test_reset();
    for (uint32_t number = 1; number <= POSTS_EVICT_HISTORY; number++) {
        uint32_t mixed = (number * 37u) % POSTS_EVICT_MIX;
        int64_t start_utc = POSTS_EVICT_NOW_S + ((int64_t)mixed - POSTS_EVICT_COMING) * 86400 + 3600;
        if (!posts_evict_post(mixed, mixed, start_utc) || !posts_evict_image(mixed)) return false;
    }
    return true;
}

static void t_posts_evict_history_folded_twice_gives_equal_states(ctest_t *test) {
    CHECK(test, posts_evict_history());
    posts_evict_other = test_state;
    CHECK(test, posts_evict_history());
    CHECK_EQ_I64(test, memcmp(&test_state, &posts_evict_other, sizeof test_state), 0);
    CHECK_EQ_U64(test, posts_evict_held(POSTS_EVICT_COMING, POSTS_EVICT_HISTORY), 10);
}

CTEST_SUITE("posts_images_evict",
            {"row_of_ended_event_makes_room", t_posts_evict_row_of_ended_event_makes_room},
            {"rows_of_upcoming_events_all_stay", t_posts_evict_rows_of_upcoming_events_all_stay},
            {"withdrawn_or_rejected_post_frees_row", t_posts_evict_withdrawn_or_rejected_post_frees_row},
            {"open_post_of_upcoming_event_keeps_row", t_posts_evict_open_post_of_upcoming_event_keeps_row},
            {"one_open_post_keeps_row", t_posts_evict_one_open_post_keeps_row},
            {"finished_row_goes_before_older_row_without_posts",
             t_posts_evict_finished_row_goes_before_older_row_without_posts},
            {"equal_starts_go_in_arrival_order", t_posts_evict_equal_starts_go_in_arrival_order},
            {"event_starting_at_fold_time_stays", t_posts_evict_event_starting_at_fold_time_stays},
            {"extreme_times", t_posts_evict_extreme_times},
            {"hash_of_evicted_post_matches_its_images", t_posts_evict_hash_of_evicted_post_matches_its_images},
            {"never_happens_with_a_free_row", t_posts_evict_never_happens_with_a_free_row},
            {"history_folded_twice_gives_equal_states", t_posts_evict_history_folded_twice_gives_equal_states})
