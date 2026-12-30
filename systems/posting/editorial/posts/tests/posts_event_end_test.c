#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posts/tests/posts_rows_kit.h"
#include "systems/posting/foreign/posting_foreign.h"

enum { POSTS_END_MANY = POSTS_EVENTS_CAP + 100 };

static const int64_t POSTS_END_NOW_S = 1800000000;
static const int64_t POSTS_END_PAST_S = 1799990000;
static const int64_t POSTS_END_AHEAD_S = 1800010000;

static posts_state posts_end_before;
static unsigned char posts_end_room[40];

static bool posts_end_put(uint32_t number, int64_t end_utc) {
    return posts_rows_event_at(number, end_utc, POSTS_END_NOW_S);
}

static bool posts_end_image(uint32_t number) {
    return posts_rows_image_at(number, POSTS_END_NOW_S);
}

static bool posts_end_same_but_unapplied(uint32_t added) {
    posts_end_before.times = test_state.times;
    posts_end_before.unapplied += added;
    return memcmp(&posts_end_before, &test_state, sizeof test_state) == 0;
}

static bool posts_end_fill(uint32_t count, int64_t end_utc) {
    test_reset();
    for (uint32_t number = 1; number <= count; number++) {
        if (!posts_end_put(number, end_utc) || !posts_end_image(number)) return false;
    }
    return true;
}

static bool posts_end_fill_unknown(uint32_t count) {
    test_reset();
    for (uint32_t number = 1; number <= count; number++) {
        if (!posts_end_image(number)) return false;
    }
    return true;
}

static void t_posts_end_unknown_end_stays_while_a_past_end_is_known(ctest_t *test) {
    CHECK(test, posts_end_fill_unknown(POSTS_EVENTS_CAP - 1));
    CHECK(test, posts_end_put(POSTS_EVENTS_CAP, POSTS_END_PAST_S));
    CHECK(test, posts_end_image(POSTS_EVENTS_CAP));
    CHECK(test, posts_rows_find(POSTS_EVENTS_CAP) != NULL);
    CHECK(test, posts_end_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, posts_rows_find(POSTS_EVENTS_CAP) == NULL);
    CHECK_EQ_U64(test, posts_rows_held(1, POSTS_EVENTS_CAP - 1), POSTS_EVENTS_CAP - 1);
    CHECK_EQ_U64(test, posts_rows_find(1)->event_end_s, 0);
}

static void t_posts_end_unknown_end_with_finished_post_stays_too(ctest_t *test) {
    CHECK(test, posts_end_fill_unknown(POSTS_EVENTS_CAP - 1));
    CHECK(test, posts_rows_post(1, 1, POSTS_END_PAST_S));
    CHECK(test, posts_end_put(POSTS_EVENTS_CAP, POSTS_END_PAST_S));
    CHECK(test, posts_end_image(POSTS_EVENTS_CAP));
    CHECK(test, posts_end_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, posts_rows_find(POSTS_EVENTS_CAP) == NULL);
    CHECK(test, posts_rows_find(1) != NULL);
}

static void t_posts_end_ended_event_never_replaces_an_unknown_end(ctest_t *test) {
    CHECK(test, posts_end_fill_unknown(POSTS_EVENTS_CAP));
    posts_end_before = test_state;
    CHECK(test, posts_end_put(POSTS_EVENTS_CAP + 1, POSTS_END_PAST_S));
    CHECK(test, posts_end_same_but_unapplied(0));
}

static void t_posts_end_upcoming_event_replaces_the_oldest_unknown_end(ctest_t *test) {
    CHECK(test, posts_end_fill_unknown(POSTS_EVENTS_CAP));
    CHECK(test, posts_end_put(POSTS_EVENTS_CAP + 1, POSTS_END_AHEAD_S));
    CHECK_EQ_U64(test, posts_rows_held(1, POSTS_EVENTS_CAP), POSTS_EVENTS_CAP);
    CHECK(test, posts_end_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, posts_rows_find(1) == NULL);
    CHECK_EQ_U64(test, posts_rows_held(2, POSTS_EVENTS_CAP + 1), POSTS_EVENTS_CAP);
}

static void t_posts_end_images_without_post_leave_upcoming_rows(ctest_t *test) {
    CHECK(test, posts_end_fill(1, POSTS_END_AHEAD_S));
    for (uint32_t number = 2; number <= POSTS_END_MANY; number++) CHECK(test, posts_end_image(number));
    CHECK(test, posts_rows_find(1) != NULL);
    CHECK_EQ_U64(test, posts_rows_find(1)->count, 1);
    CHECK_EQ_U64(test, posts_rows_held(POSTS_END_MANY - POSTS_EVENTS_CAP + 2, POSTS_END_MANY), POSTS_EVENTS_CAP - 1);
}

static void t_posts_end_all_upcoming_refuses_and_counts(ctest_t *test) {
    CHECK(test, posts_end_fill(POSTS_EVENTS_CAP, POSTS_END_AHEAD_S));
    posts_end_before = test_state;
    CHECK(test, !posts_end_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, posts_end_put(POSTS_EVENTS_CAP + 1, POSTS_END_AHEAD_S));
    CHECK(test, !posts_end_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, posts_end_same_but_unapplied(2));
}

static void t_posts_end_earliest_end_goes_first_then_lowest_id(ctest_t *test) {
    CHECK(test, posts_end_fill(POSTS_EVENTS_CAP, POSTS_END_PAST_S));
    CHECK(test, posts_end_put(40, POSTS_END_PAST_S - 1));
    CHECK(test, posts_end_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, posts_rows_find(40) == NULL);
    CHECK(test, posts_end_image(POSTS_EVENTS_CAP + 2));
    CHECK(test, posts_rows_find(1) == NULL);
    CHECK_EQ_U64(test, posts_rows_held(2, POSTS_EVENTS_CAP + 2), POSTS_EVENTS_CAP);
}

static void t_posts_end_event_ending_at_fold_time_stays(ctest_t *test) {
    CHECK(test, posts_end_fill(POSTS_EVENTS_CAP, POSTS_END_NOW_S));
    CHECK(test, !posts_end_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, posts_rows_image_at(POSTS_EVENTS_CAP + 1, POSTS_END_NOW_S + 1));
    CHECK(test, posts_rows_find(1) == NULL);
}

static void t_posts_end_open_post_does_not_hold_an_ended_event(ctest_t *test) {
    uint8_t post_id[16];
    uint8_t hash[32];
    CHECK(test, posts_end_fill(POSTS_EVENTS_CAP, POSTS_END_PAST_S));
    CHECK(test, posts_rows_post(1, 1, POSTS_END_AHEAD_S));
    CHECK(test, posts_end_put(POSTS_EVENTS_CAP + 1, POSTS_END_AHEAD_S));
    CHECK(test, posts_end_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, posts_rows_find(1) == NULL);
    test_make_id(post_id, 0xA0, 1);
    CHECK(test, posts_post_content_hash(&test_state, post_id, hash));
    CHECK_EQ_MEM(test, posts_find(&test_state, post_id)->content_hash, 32, hash, 32);
}

static void t_posts_end_moved_event_is_judged_by_its_new_end(ctest_t *test) {
    CHECK(test, posts_end_fill(POSTS_EVENTS_CAP, POSTS_END_PAST_S));
    CHECK(test, posts_end_put(1, POSTS_END_AHEAD_S));
    CHECK_EQ_U64(test, posts_rows_find(1)->count, 1);
    CHECK_EQ_U64(test, posts_rows_find(1)->order, 1);
    CHECK(test, posts_end_image(POSTS_EVENTS_CAP + 1));
    CHECK(test, posts_rows_find(1) != NULL);
    CHECK(test, posts_rows_find(2) == NULL);
}

static void t_posts_end_new_images_keep_the_known_end(ctest_t *test) {
    CHECK(test, posts_end_fill(1, POSTS_END_AHEAD_S));
    CHECK(test, posts_end_image(1));
    CHECK_EQ_U64(test, posts_rows_find(1)->event_end_s, 1800010000);
    CHECK_EQ_U64(test, posts_rows_find(1)->order, 2);
}

static void posts_end_check_kept(ctest_t *test, int64_t end_utc, uint32_t kept) {
    test_reset();
    CHECK(test, posts_rows_event_at(1, end_utc, INT64_MIN / 1000000));
    CHECK(test, posts_rows_find(1) == NULL);
    CHECK(test, posts_rows_image_at(1, INT64_MIN / 1000000));
    CHECK_EQ_U64(test, posts_rows_find(1)->event_end_s, kept);
}

static void t_posts_end_kept_seconds_are_never_zero_or_wrapped(ctest_t *test) {
    posts_end_check_kept(test, INT64_MIN, 1);
    posts_end_check_kept(test, 0, 1);
    posts_end_check_kept(test, 1, 1);
    posts_end_check_kept(test, 2, 2);
    posts_end_check_kept(test, 4294967295, 4294967295);
    posts_end_check_kept(test, 4294967296, 4294967295);
    posts_end_check_kept(test, INT64_MAX, 4294967295);
}

static void posts_end_check_refused(ctest_t *test, const calendar_event_set *event) {
    posts_end_before = test_state;
    CHECK(test, !posts_rows_fold_event(event, POSTS_END_NOW_S));
    CHECK(test, posts_end_same_but_unapplied(1));
}

static void t_posts_end_bad_event_changes_nothing(ctest_t *test) {
    calendar_event_set good = posts_rows_event(POSTS_EVENTS_CAP + 1, POSTS_END_AHEAD_S);
    calendar_event_set bad = good;
    CHECK(test, posts_end_fill(POSTS_EVENTS_CAP, POSTS_END_PAST_S));
    bad.end_utc = bad.start_utc - 1;
    posts_end_check_refused(test, &bad);
    bad = good;
    bad.brand = 0;
    posts_end_check_refused(test, &bad);
    bad = good;
    bad.status = 255;
    posts_end_check_refused(test, &bad);
    bad = good;
    bad.kind = 255;
    posts_end_check_refused(test, &bad);
    bad = good;
    bad.flags = 255;
    posts_end_check_refused(test, &bad);
    bad = good;
    bad.reserved[0] = 1;
    posts_end_check_refused(test, &bad);
    bad = good;
    memset(bad.event_id, 0, 16);
    posts_end_check_refused(test, &bad);
}

static void t_posts_end_wrong_length_changes_nothing(ctest_t *test) {
    calendar_event_set event = posts_rows_event(1, POSTS_END_AHEAD_S);
    ev_head head = {.len = 39, .kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .seq = 1};
    test_reset();
    posts_end_before = test_state;
    CHECK(test, !posts_fold(&test_state, &head, &event));
    CHECK(test, posts_end_same_but_unapplied(1));
}

static void t_posts_end_module_folds_the_event(ctest_t *test) {
    calendar_event_set event = posts_rows_event(1, POSTS_END_AHEAD_S);
    ev_head head = {.len = 40, .kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .seq = 1};
    const ev_selector *selector = &posts_module.selectors[0];
    uint32_t folded = 0;
    test_reset();
    CHECK(test, posts_end_image(1));
    memcpy(posts_end_room, &event, sizeof event);
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind != head.kind) continue;
        selector->folds[index].fold(&test_state, &head, posts_end_room);
        folded += 1u;
    }
    CHECK_EQ_U64(test, folded, 1);
    CHECK_EQ_U64(test, posts_rows_find(1)->event_end_s, 1800010000);
}

CTEST_SUITE("posts_event_end",
            {"unknown_end_stays_while_a_past_end_is_known", t_posts_end_unknown_end_stays_while_a_past_end_is_known},
            {"unknown_end_with_finished_post_stays_too", t_posts_end_unknown_end_with_finished_post_stays_too},
            {"ended_event_never_replaces_an_unknown_end", t_posts_end_ended_event_never_replaces_an_unknown_end},
            {"upcoming_event_replaces_the_oldest_unknown_end",
             t_posts_end_upcoming_event_replaces_the_oldest_unknown_end},
            {"images_without_post_leave_upcoming_rows", t_posts_end_images_without_post_leave_upcoming_rows},
            {"all_upcoming_refuses_and_counts", t_posts_end_all_upcoming_refuses_and_counts},
            {"earliest_end_goes_first_then_lowest_id", t_posts_end_earliest_end_goes_first_then_lowest_id},
            {"event_ending_at_fold_time_stays", t_posts_end_event_ending_at_fold_time_stays},
            {"open_post_does_not_hold_an_ended_event", t_posts_end_open_post_does_not_hold_an_ended_event},
            {"moved_event_is_judged_by_its_new_end", t_posts_end_moved_event_is_judged_by_its_new_end},
            {"new_images_keep_the_known_end", t_posts_end_new_images_keep_the_known_end},
            {"kept_seconds_are_never_zero_or_wrapped", t_posts_end_kept_seconds_are_never_zero_or_wrapped},
            {"bad_event_changes_nothing", t_posts_end_bad_event_changes_nothing},
            {"wrong_length_changes_nothing", t_posts_end_wrong_length_changes_nothing},
            {"module_folds_the_event", t_posts_end_module_folds_the_event})
