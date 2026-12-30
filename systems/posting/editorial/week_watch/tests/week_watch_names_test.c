#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/week_watch/week_watch.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

enum {
    WEEK_NAMES_MONDAY = 1800230400,
    WEEK_NAMES_DAY = 86400,
    WEEK_NAMES_HOUR = 3600,
    WEEK_NAMES_PUBLISHED = 1,
    WEEK_NAMES_POST = 9
};

static const int64_t WEEK_NAMES_NOW_US = INT64_C(1800230400) * 1000000;
static const uint8_t WEEK_NAMES_EIGHT[POST_NIGHTS_MOST] = {1, 2, 3, 4, 5, 6, 7, 8};

static week_watch_state week_names_state;
static week_watch_change week_names_changes[WEEK_WATCH_MARKED];
static uint8_t week_names_sums[4][WEEK_WATCH_HASH_BYTES];
static const uint8_t week_names_post[WEEK_WATCH_ID_BYTES] = {WEEK_NAMES_POST};
static uint64_t week_names_source;

static void week_names_test_open(void) {
    memset(&week_names_state, 0, sizeof week_names_state);
    week_names_source = 0u;
}

static void week_names_test_event(uint8_t number, int64_t start_utc, int64_t end_utc, uint8_t status) {
    week_watch_event core = {.start_utc = start_utc, .end_utc = end_utc, .status = status, .brand = 1u};
    core.event_id[0] = number;
    week_names_source += 1u;
    const posting_event_fact fact = {.event_id = core.event_id, .source_seq = week_names_source,
                                     .time_us = WEEK_NAMES_NOW_US, .end_utc = end_utc, .kind = POSTING_EVENT_CORE};
    week_watch_event_core(&week_names_state, &fact, &core);
}

static void week_names_test_name(uint8_t number, const char *name, uint32_t len) {
    uint8_t event_id[WEEK_WATCH_ID_BYTES] = {0};
    event_id[0] = number;
    week_names_source += 1u;
    const posting_event_fact fact = {.event_id = event_id, .source_seq = week_names_source,
                                     .time_us = WEEK_NAMES_NOW_US, .kind = POSTING_EVENT_NAME};
    week_watch_event_name(&week_names_state, &fact, name, len);
}

static void week_names_test_remove(uint8_t number) {
    uint8_t event_id[WEEK_WATCH_ID_BYTES] = {0};
    event_id[0] = number;
    week_names_source += 1u;
    const posting_event_fact fact = {.event_id = event_id, .source_seq = week_names_source,
                                     .time_us = WEEK_NAMES_NOW_US, .kind = POSTING_EVENT_REMOVED};
    week_watch_event_removed(&week_names_state, &fact);
}

static void week_names_test_write(const uint8_t *post_id, uint8_t hash_byte, int64_t start_utc) {
    uint8_t hash[WEEK_WATCH_HASH_BYTES] = {hash_byte};
    const week_watch_written written = {.post_id = post_id, .text_hash = hash, .start_utc = start_utc,
                                        .revision = 1u, .brand = 1u, .channel = 1u};
    week_watch_text(&week_names_state, &written);
}

static void week_names_test_approve(void) {
    week_watch_approved(&week_names_state, week_names_post);
}

static void week_names_test_names(const uint8_t *event_numbers, uint8_t count, int64_t now_utc) {
    uint8_t event_ids[POST_NIGHTS_MOST][POST_NIGHTS_ID_BYTES] = {{0}};
    for (uint8_t index = 0u; index < count; index++) event_ids[index][0] = event_numbers[index];
    const post_nights_fact fact = {.post_id = week_names_post, .event_ids = &event_ids[0][0],
                                   .now_utc = now_utc, .count = count};
    week_watch_names(&week_names_state, &fact);
}

static void week_names_test_names_one(uint8_t number, int64_t now_utc) {
    const uint8_t numbers[1] = {number};
    week_names_test_names(numbers, 1u, now_utc);
}

static void week_names_test_names_two(uint8_t first, uint8_t second, int64_t now_utc) {
    const uint8_t numbers[2] = {first, second};
    week_names_test_names(numbers, 2u, now_utc);
}

static uint32_t week_names_test_changes(const week_watch_mark *mark, int64_t now_utc) {
    const week_watch_post *post = week_watch_find(&week_names_state, week_names_post);
    const week_watch_since since = {.post = post, .mark = mark, .now_utc = now_utc};
    return week_watch_changes(&week_names_state, &since, week_names_changes, WEEK_WATCH_MARKED);
}

static void week_names_test_fill_posts(uint8_t first_number, uint8_t count, int64_t start_utc) {
    uint8_t number = first_number;
    for (uint8_t offset = 0u; offset < count; offset++) {
        uint8_t post_id[WEEK_WATCH_ID_BYTES] = {0};
        post_id[0] = number;
        week_names_test_write(post_id, number, start_utc);
        number += 1u;
    }
}

static void week_names_test_late_open(int64_t end_utc) {
    const int64_t start_utc = WEEK_NAMES_MONDAY + 8 * WEEK_NAMES_DAY;
    week_names_test_open();
    week_names_test_event(2u, start_utc, end_utc, WEEK_NAMES_PUBLISHED);
    week_names_test_names_one(2u, WEEK_NAMES_MONDAY);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
}

static void week_names_test_add_named_eight(void) {
    for (uint8_t number = 1u; number <= 8u; number++) {
        const int64_t start_utc = WEEK_NAMES_MONDAY + (30 + number) * WEEK_NAMES_DAY;
        week_names_test_event(number, start_utc, start_utc + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    }
}

static void week_names_test_add_week_events(uint8_t first_number, uint8_t count) {
    uint8_t number = first_number;
    for (uint8_t offset = 0u; offset < count; offset++) {
        const int64_t start_utc = WEEK_NAMES_MONDAY + WEEK_NAMES_DAY + offset * WEEK_NAMES_HOUR;
        week_names_test_event(number, start_utc, start_utc + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
        number += 1u;
    }
}

static week_watch_sum_room week_names_room;

static bool week_names_test_sum(uint8_t which) {
    if (!week_watch_sheet_sum(&week_names_state, week_names_post, WEEK_NAMES_MONDAY, &week_names_room)) return false;
    memcpy(week_names_sums[which], week_names_room.sum, sizeof week_names_room.sum);
    return true;
}

static void week_names_test_a_named_night_outside_the_week_is_in_the_mark(ctest_t *test) {
    const int64_t far_start = WEEK_NAMES_MONDAY + 30 * WEEK_NAMES_DAY;
    const week_watch_post *post;
    week_names_test_open();
    week_names_test_event(2u, far_start, far_start + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    week_names_test_names_one(2u, WEEK_NAMES_MONDAY);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
    post = week_watch_find(&week_names_state, week_names_post);
    CHECK(test, post != NULL);
    if (post == NULL) return;
    CHECK_EQ_U64(test, post->written.count, 1u);
    CHECK_EQ_U64(test, post->written.seen[0].event_id[0], 2u);
    CHECK_EQ_U64(test, post->written.cut, 0u);
    CHECK_EQ_U64(test, post->written.set, 1u);
}

static void week_names_test_a_night_without_a_name_is_not(ctest_t *test) {
    const int64_t far_start = WEEK_NAMES_MONDAY + 30 * WEEK_NAMES_DAY;
    const week_watch_post *post;
    week_names_test_open();
    week_names_test_event(2u, far_start, far_start + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    week_names_test_name(2u, "Far Show", 8u);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
    post = week_watch_find(&week_names_state, week_names_post);
    CHECK(test, post != NULL);
    if (post == NULL) return;
    CHECK_EQ_U64(test, post->written.count, 0u);
    CHECK_EQ_U64(test, post->written.cut, 0u);
    CHECK_EQ_U64(test, week_names_test_changes(&post->written, WEEK_NAMES_MONDAY), 0u);
}

static void week_names_test_named_far_open(void) {
    const int64_t far_start = WEEK_NAMES_MONDAY + 30 * WEEK_NAMES_DAY;
    week_names_test_open();
    week_names_test_event(2u, far_start, far_start + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    week_names_test_name(2u, "Old Show", 8u);
    week_names_test_names_one(2u, WEEK_NAMES_MONDAY);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
    week_names_test_approve();
}

static void week_names_test_a_move_a_rename_and_a_removal_of_a_named_night_are_told(ctest_t *test) {
    const int64_t far_start = WEEK_NAMES_MONDAY + 30 * WEEK_NAMES_DAY;
    const week_watch_post *post;
    week_names_test_named_far_open();
    post = week_watch_find(&week_names_state, week_names_post);
    CHECK(test, post != NULL);
    if (post == NULL) return;
    CHECK_EQ_U64(test, week_names_test_changes(&post->written, WEEK_NAMES_MONDAY), 0u);
    week_names_test_event(2u, far_start + WEEK_NAMES_HOUR, far_start + 2 * WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    CHECK_EQ_U64(test, week_names_test_changes(&post->written, WEEK_NAMES_MONDAY), 1u);
    CHECK_EQ_U64(test, week_names_changes[0].kind, WEEK_WATCH_MOVED);
    week_names_test_approve();
    week_names_test_name(2u, "New Show", 8u);
    CHECK_EQ_U64(test, week_names_test_changes(&post->written, WEEK_NAMES_MONDAY), 1u);
    CHECK_EQ_U64(test, week_names_changes[0].kind, WEEK_WATCH_RENAMED);
    week_names_test_approve();
    week_names_test_remove(2u);
    CHECK_EQ_U64(test, week_names_test_changes(&post->written, WEEK_NAMES_MONDAY), 1u);
    CHECK_EQ_U64(test, week_names_changes[0].kind, WEEK_WATCH_REMOVED);
}

static void week_names_test_move_named(ctest_t *test, uint8_t number) {
    const int64_t start_utc = WEEK_NAMES_MONDAY + (30 + number) * WEEK_NAMES_DAY;
    const week_watch_post *post = week_watch_find(&week_names_state, week_names_post);
    week_names_test_event(number, start_utc + WEEK_NAMES_HOUR, start_utc + 2 * WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    CHECK_EQ_U64(test, week_names_test_changes(&post->written, WEEK_NAMES_MONDAY), 1u);
    CHECK_EQ_U64(test, week_names_changes[0].kind, WEEK_WATCH_MOVED);
    CHECK_EQ_U64(test, week_names_changes[0].before->event_id[0], number);
    week_names_test_event(number, start_utc, start_utc + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    CHECK_EQ_U64(test, week_names_test_changes(&post->written, WEEK_NAMES_MONDAY), 0u);
}

static void week_names_test_all_named_move(ctest_t *test) {
    for (uint8_t number = 1u; number <= 8u; number++) week_names_test_move_named(test, number);
}

static void week_names_test_eight_without_cut(ctest_t *test) {
    const week_watch_post *post;
    week_names_test_open();
    week_names_test_add_named_eight();
    week_names_test_add_week_events(21u, 16u);
    week_names_test_names(WEEK_NAMES_EIGHT, 8u, WEEK_NAMES_MONDAY);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
    post = week_watch_find(&week_names_state, week_names_post);
    CHECK(test, post != NULL);
    if (post == NULL) return;
    CHECK_EQ_U64(test, post->written.count, 24u);
    CHECK_EQ_U64(test, post->written.cut, 0u);
    week_names_test_event(40u, WEEK_NAMES_MONDAY + 2 * WEEK_NAMES_DAY,
                          WEEK_NAMES_MONDAY + 2 * WEEK_NAMES_DAY + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    CHECK_EQ_U64(test, week_names_test_changes(&post->written, WEEK_NAMES_MONDAY), 1u);
    CHECK_EQ_U64(test, week_names_changes[0].kind, WEEK_WATCH_NEW);
    CHECK_EQ_U64(test, week_names_changes[0].after->event_id[0], 40u);
}

static void week_names_test_eight_with_cut(ctest_t *test) {
    const week_watch_post *post;
    week_names_test_open();
    week_names_test_add_named_eight();
    week_names_test_add_week_events(21u, 17u);
    week_names_test_names(WEEK_NAMES_EIGHT, 8u, WEEK_NAMES_MONDAY);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
    post = week_watch_find(&week_names_state, week_names_post);
    CHECK(test, post != NULL);
    if (post == NULL) return;
    CHECK_EQ_U64(test, post->written.count, 24u);
    CHECK_EQ_U64(test, post->written.cut, 1u);
    week_names_test_all_named_move(test);
}

static void week_names_test_eight_named_nights_do_not_push_out_the_week(ctest_t *test) {
    week_names_test_eight_without_cut(test);
    week_names_test_eight_with_cut(test);
}

static void week_names_test_a_named_night_inside_the_week_stands_once(ctest_t *test) {
    const int64_t start_utc = WEEK_NAMES_MONDAY + 2 * WEEK_NAMES_DAY;
    const week_watch_post *post;
    week_names_test_open();
    week_names_test_event(2u, start_utc, start_utc + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    week_names_test_names_one(2u, WEEK_NAMES_MONDAY);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
    post = week_watch_find(&week_names_state, week_names_post);
    CHECK(test, post != NULL);
    if (post == NULL) return;
    CHECK_EQ_U64(test, post->written.count, 1u);
    CHECK_EQ_U64(test, post->written.seen[0].event_id[0], 2u);
    week_names_test_event(2u, start_utc + WEEK_NAMES_HOUR, start_utc + 2 * WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    CHECK_EQ_U64(test, week_names_test_changes(&post->written, WEEK_NAMES_MONDAY), 1u);
    CHECK_EQ_U64(test, week_names_changes[0].kind, WEEK_WATCH_MOVED);
}

static void week_names_test_stays_posts(ctest_t *test) {
    const int64_t first_end = WEEK_NAMES_MONDAY + 8 * WEEK_NAMES_DAY;
    const int64_t last_end = WEEK_NAMES_MONDAY + 12 * WEEK_NAMES_DAY;
    uint8_t out_id[WEEK_WATCH_ID_BYTES] = {0};
    week_names_test_open();
    week_names_test_event(2u, WEEK_NAMES_MONDAY + 7 * WEEK_NAMES_DAY, first_end, WEEK_NAMES_PUBLISHED);
    week_names_test_event(3u, WEEK_NAMES_MONDAY + 10 * WEEK_NAMES_DAY, last_end, WEEK_NAMES_PUBLISHED);
    week_names_test_names_two(2u, 3u, WEEK_NAMES_MONDAY);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
    week_names_test_fill_posts(20u, 31u, WEEK_NAMES_MONDAY + 4 * WEEK_NAMES_DAY);
    CHECK(test, week_watch_full(&week_names_state, WEEK_NAMES_MONDAY + 7 * WEEK_NAMES_DAY));
    CHECK(test, !week_watch_expire(&week_names_state, WEEK_NAMES_MONDAY + 7 * WEEK_NAMES_DAY, out_id));
    CHECK(test, week_watch_full(&week_names_state, first_end + 1));
    CHECK(test, !week_watch_expire(&week_names_state, first_end + 1, out_id));
    CHECK(test, !week_watch_full(&week_names_state, last_end + 1));
    CHECK(test, week_watch_expire(&week_names_state, last_end + 1, out_id));
    CHECK_EQ_U64(test, out_id[0], WEEK_NAMES_POST);
}

static void week_names_test_stays_left_out(ctest_t *test) {
    const int64_t first_end = WEEK_NAMES_MONDAY + 8 * WEEK_NAMES_DAY;
    const int64_t last_end = WEEK_NAMES_MONDAY + 12 * WEEK_NAMES_DAY;
    uint8_t out_id[WEEK_WATCH_ID_BYTES] = {0};
    week_names_test_open();
    week_names_test_event(2u, WEEK_NAMES_MONDAY + 7 * WEEK_NAMES_DAY, first_end, WEEK_NAMES_PUBLISHED);
    week_names_test_event(3u, WEEK_NAMES_MONDAY + 10 * WEEK_NAMES_DAY, last_end, WEEK_NAMES_PUBLISHED);
    week_names_test_fill_posts(20u, 32u, WEEK_NAMES_MONDAY + 4 * WEEK_NAMES_DAY);
    week_names_test_names_two(2u, 3u, WEEK_NAMES_MONDAY);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
    CHECK(test, week_watch_is_left_out(&week_names_state, week_names_post));
    CHECK(test, week_watch_full(&week_names_state, WEEK_NAMES_MONDAY + 7 * WEEK_NAMES_DAY));
    CHECK(test, !week_watch_expire(&week_names_state, WEEK_NAMES_MONDAY + 7 * WEEK_NAMES_DAY, out_id));
    CHECK(test, week_watch_is_left_out(&week_names_state, week_names_post));
    CHECK(test, week_watch_expire(&week_names_state, last_end + 1, out_id));
    CHECK(test, !week_watch_is_left_out(&week_names_state, week_names_post));
    CHECK(test, !week_watch_full(&week_names_state, last_end + 1));
    CHECK_EQ_U64(test, week_watch_left_out_count(&week_names_state, out_id), 0u);
}

static void week_names_test_the_post_stays_until_the_last_named_night_is_over(ctest_t *test) {
    week_names_test_stays_posts(test);
    week_names_test_stays_left_out(test);
}

static void week_names_test_a_named_night_that_moves_later_keeps_the_post_longer(ctest_t *test) {
    uint8_t out_id[WEEK_WATCH_ID_BYTES] = {0};
    week_names_test_late_open(WEEK_NAMES_MONDAY + 9 * WEEK_NAMES_DAY);
    CHECK(test, week_watch_expire(&week_names_state, WEEK_NAMES_MONDAY + 9 * WEEK_NAMES_DAY + 1, out_id));
    CHECK_EQ_U64(test, out_id[0], WEEK_NAMES_POST);
    week_names_test_late_open(WEEK_NAMES_MONDAY + 9 * WEEK_NAMES_DAY);
    week_names_test_event(2u, WEEK_NAMES_MONDAY + 10 * WEEK_NAMES_DAY,
                          WEEK_NAMES_MONDAY + 12 * WEEK_NAMES_DAY, WEEK_NAMES_PUBLISHED);
    CHECK(test, !week_watch_expire(&week_names_state, WEEK_NAMES_MONDAY + 9 * WEEK_NAMES_DAY + 1, out_id));
    CHECK(test, !week_watch_expire(&week_names_state, WEEK_NAMES_MONDAY + 12 * WEEK_NAMES_DAY, out_id));
    CHECK(test, week_watch_expire(&week_names_state, WEEK_NAMES_MONDAY + 12 * WEEK_NAMES_DAY + 1, out_id));
    CHECK_EQ_U64(test, out_id[0], WEEK_NAMES_POST);
}

static void week_names_test_a_new_list_with_the_same_text_takes_a_new_mark(ctest_t *test) {
    const int64_t far_start = WEEK_NAMES_MONDAY + 30 * WEEK_NAMES_DAY;
    const week_watch_post *post;
    week_names_test_open();
    week_names_test_event(2u, far_start, far_start + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    week_names_test_names_one(2u, WEEK_NAMES_MONDAY);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
    week_names_test_approve();
    post = week_watch_find(&week_names_state, week_names_post);
    CHECK(test, post != NULL);
    if (post == NULL) return;
    CHECK_EQ_U64(test, week_names_test_changes(&post->written, WEEK_NAMES_MONDAY), 0u);
    week_names_test_event(2u, far_start + WEEK_NAMES_HOUR, far_start + 2 * WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    CHECK_EQ_U64(test, week_names_test_changes(&post->written, WEEK_NAMES_MONDAY), 1u);
    CHECK_EQ_U64(test, week_names_changes[0].kind, WEEK_WATCH_MOVED);
    week_names_test_names_one(2u, WEEK_NAMES_MONDAY);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
    CHECK_EQ_U64(test, week_names_test_changes(&post->written, WEEK_NAMES_MONDAY), 0u);
    CHECK_EQ_U64(test, post->written.count, 1u);
}

static void week_names_test_the_sum_changes_with_a_named_night(ctest_t *test) {
    const int64_t far_start = WEEK_NAMES_MONDAY + 30 * WEEK_NAMES_DAY;
    week_names_test_open();
    week_names_test_event(2u, far_start, far_start + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    week_names_test_names_one(2u, WEEK_NAMES_MONDAY);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
    week_names_test_approve();
    CHECK(test, !week_names_test_sum(0u));
    week_names_test_event(2u, far_start + WEEK_NAMES_HOUR, far_start + 2 * WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    CHECK(test, week_names_test_sum(0u));
    week_names_test_event(2u, far_start + 2 * WEEK_NAMES_HOUR, far_start + 3 * WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    CHECK(test, week_names_test_sum(1u));
    CHECK(test, memcmp(week_names_sums[0], week_names_sums[1], WEEK_WATCH_HASH_BYTES) != 0);
    week_names_test_event(2u, far_start + WEEK_NAMES_HOUR, far_start + 2 * WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    CHECK(test, week_names_test_sum(2u));
    CHECK_EQ_I64(test, memcmp(week_names_sums[0], week_names_sums[2], WEEK_WATCH_HASH_BYTES), 0);
    week_names_test_event(2u, far_start, far_start + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    CHECK(test, !week_names_test_sum(0u));
}

static void week_names_test_empty_case(ctest_t *test, bool empty_list) {
    const int64_t far_start = WEEK_NAMES_MONDAY + 30 * WEEK_NAMES_DAY;
    const int64_t week_start = WEEK_NAMES_MONDAY + 2 * WEEK_NAMES_DAY;
    const week_watch_post *post;
    uint8_t out_id[WEEK_WATCH_ID_BYTES] = {0};
    week_names_test_open();
    week_names_test_event(2u, far_start, far_start + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    week_names_test_event(4u, week_start, week_start + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    if (empty_list) week_names_test_names(NULL, 0u, WEEK_NAMES_MONDAY);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
    week_names_test_approve();
    post = week_watch_find(&week_names_state, week_names_post);
    CHECK(test, post != NULL);
    if (post == NULL) return;
    CHECK(test, post_nights_find(&week_names_state.names, week_names_post) == NULL);
    CHECK_EQ_U64(test, post->written.count, 1u);
    CHECK_EQ_U64(test, post->written.seen[0].event_id[0], 4u);
    CHECK_EQ_U64(test, week_names_test_changes(&post->written, WEEK_NAMES_MONDAY), 0u);
    CHECK(test, week_watch_expire(&week_names_state, WEEK_NAMES_MONDAY + 7 * WEEK_NAMES_DAY, out_id));
    CHECK_EQ_U64(test, out_id[0], WEEK_NAMES_POST);
}

static void week_names_test_an_empty_list_is_as_no_list(ctest_t *test) {
    week_names_test_empty_case(test, false);
    week_names_test_empty_case(test, true);
}

static uint8_t week_names_test_use(void) {
    const post_nights_row *row = post_nights_find(&week_names_state.names, week_names_post);
    return row == NULL ? UINT8_MAX : row->use;
}

static void week_names_test_named_post(void) {
    week_names_test_open();
    week_names_test_event(4u, WEEK_NAMES_MONDAY + 14 * WEEK_NAMES_DAY, WEEK_NAMES_MONDAY + 14 * WEEK_NAMES_DAY + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    week_names_test_names_one(4u, WEEK_NAMES_MONDAY);
    week_names_test_write(week_names_post, 1u, WEEK_NAMES_MONDAY);
}

static void week_names_test_the_row_follows_the_post(ctest_t *test) {
    static const uint8_t other_pub[WEEK_WATCH_ID_BYTES] = {77};
    uint8_t pub_id[WEEK_WATCH_ID_BYTES];
    week_names_test_named_post();
    CHECK_EQ_U64(test, week_names_test_use(), POST_NIGHTS_DRAFT);
    week_names_test_approve();
    CHECK_EQ_U64(test, week_names_test_use(), POST_NIGHTS_WAITS);
    week_watch_online(&week_names_state, week_names_post, other_pub);
    CHECK_EQ_U64(test, week_names_test_use(), POST_NIGHTS_WAITS);
    CHECK(test, publications_key(week_names_post, 1u, 1u, pub_id));
    week_watch_online(&week_names_state, week_names_post, pub_id);
    CHECK_EQ_U64(test, week_names_test_use(), POST_NIGHTS_ONLINE);
    week_names_test_write(week_names_post, 2u, WEEK_NAMES_MONDAY);
    CHECK_EQ_U64(test, week_names_test_use(), POST_NIGHTS_DRAFT);
    week_watch_withdrawn(&week_names_state, week_names_post);
    CHECK_EQ_U64(test, week_names_test_use(), POST_NIGHTS_STOPPED);
    week_names_test_write(week_names_post, 2u, WEEK_NAMES_MONDAY);
    CHECK_EQ_U64(test, week_names_test_use(), POST_NIGHTS_DRAFT);
    (void)week_watch_rejected(&week_names_state, week_names_post);
    CHECK_EQ_U64(test, week_names_test_use(), POST_NIGHTS_STOPPED);
}

static void week_names_test_a_rejected_correction_leaves_the_post_online(ctest_t *test) {
    uint8_t pub_id[WEEK_WATCH_ID_BYTES];
    week_names_test_named_post();
    week_names_test_approve();
    CHECK(test, publications_key(week_names_post, 1u, 1u, pub_id));
    week_watch_online(&week_names_state, week_names_post, pub_id);
    week_names_test_write(week_names_post, 2u, WEEK_NAMES_MONDAY);
    CHECK(test, week_watch_rejected(&week_names_state, week_names_post));
    CHECK_EQ_U64(test, week_names_test_use(), POST_NIGHTS_ONLINE);
}

static uint32_t week_names_test_told_when_over(uint8_t status, bool is_online) {
    const int64_t past = WEEK_NAMES_MONDAY - 14 * WEEK_NAMES_DAY;
    const week_watch_post *post;
    week_names_test_named_post();
    week_names_test_event(4u, past, past + WEEK_NAMES_HOUR, WEEK_NAMES_PUBLISHED);
    week_names_test_approve();
    if (is_online) week_watch_online(&week_names_state, week_names_post, week_names_post);
    if (status == 0u) week_names_test_remove(4u);
    else week_names_test_event(4u, past, past + WEEK_NAMES_HOUR, status);
    post = week_watch_find(&week_names_state, week_names_post);
    return week_names_test_changes(is_online ? &post->online : &post->sent, WEEK_NAMES_MONDAY);
}

static void week_names_test_a_named_night_that_is_over_is_told_until_the_post_is_out(ctest_t *test) {
    static const uint8_t statuses[] = {0u, WEEK_WATCH_CANCELLED, 4u};
    for (uint32_t index = 0u; index < sizeof statuses; index++) {
        CHECK_EQ_U64(test, week_names_test_told_when_over(statuses[index], false), 1u);
        CHECK_EQ_U64(test, week_names_test_told_when_over(statuses[index], true), 0u);
    }
    CHECK_EQ_U64(test, week_names_test_told_when_over(WEEK_WATCH_COMPLETED, false), 0u);
}

CTEST_SUITE("week_watch_names",
            {"a_named_night_outside_the_week_is_in_the_mark",
             week_names_test_a_named_night_outside_the_week_is_in_the_mark},
            {"a_night_without_a_name_is_not", week_names_test_a_night_without_a_name_is_not},
            {"a_move_a_rename_and_a_removal_of_a_named_night_are_told",
             week_names_test_a_move_a_rename_and_a_removal_of_a_named_night_are_told},
            {"eight_named_nights_do_not_push_out_the_week",
             week_names_test_eight_named_nights_do_not_push_out_the_week},
            {"a_named_night_inside_the_week_stands_once",
             week_names_test_a_named_night_inside_the_week_stands_once},
            {"the_post_stays_until_the_last_named_night_is_over",
             week_names_test_the_post_stays_until_the_last_named_night_is_over},
            {"a_named_night_that_moves_later_keeps_the_post_longer",
             week_names_test_a_named_night_that_moves_later_keeps_the_post_longer},
            {"a_new_list_with_the_same_text_takes_a_new_mark",
             week_names_test_a_new_list_with_the_same_text_takes_a_new_mark},
            {"the_sum_changes_with_a_named_night", week_names_test_the_sum_changes_with_a_named_night},
            {"an_empty_list_is_as_no_list", week_names_test_an_empty_list_is_as_no_list},
            {"the_row_follows_the_post", week_names_test_the_row_follows_the_post},
            {"a_rejected_correction_leaves_the_post_online", week_names_test_a_rejected_correction_leaves_the_post_online},
            {"a_named_night_that_is_over_is_told_until_the_post_is_out",
             week_names_test_a_named_night_that_is_over_is_told_until_the_post_is_out})
