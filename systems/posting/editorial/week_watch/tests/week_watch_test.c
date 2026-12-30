#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/week_watch/week_watch.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

enum { KIT_MONDAY = 1800230400, KIT_NOW = KIT_MONDAY, KIT_FRIDAY = KIT_MONDAY + 4 * 86400, KIT_HOUR = 3600 };

static const int64_t KIT_NOW_US = INT64_C(1800230400) * 1000000;

static week_watch_state kit_state;
static week_watch_change kit_changes[8];
static const uint8_t kit_post[WEEK_WATCH_ID_BYTES] = {9};
static uint64_t kit_source;

static void kit_event(uint16_t num, int64_t start_utc, uint8_t status) {
    week_watch_event core = {.start_utc = start_utc, .end_utc = start_utc + KIT_HOUR, .status = status, .brand = 1u};
    core.event_id[0] = (uint8_t)(num & UINT8_MAX);
    core.event_id[1] = (uint8_t)(num >> 8);
    kit_source += 1u;
    posting_event_fact fact = {.event_id = core.event_id, .source_seq = kit_source, .time_us = KIT_NOW_US,
                               .end_utc = core.end_utc, .kind = POSTING_EVENT_CORE};
    week_watch_event_core(&kit_state, &fact, &core);
}

static void kit_name(const uint8_t *event_id, const char *name, uint32_t len) {
    kit_source += 1u;
    posting_event_fact fact = {.event_id = event_id, .source_seq = kit_source, .time_us = KIT_NOW_US,
                               .kind = POSTING_EVENT_NAME};
    week_watch_event_name(&kit_state, &fact, name, len);
}

static void kit_remove(const uint8_t *event_id) {
    kit_source += 1u;
    posting_event_fact fact = {.event_id = event_id, .source_seq = kit_source, .time_us = KIT_NOW_US,
                               .kind = POSTING_EVENT_REMOVED};
    week_watch_event_removed(&kit_state, &fact);
}

static void kit_write(uint8_t text) {
    uint8_t hash[WEEK_WATCH_HASH_BYTES] = {text};
    week_watch_written written = {.post_id = kit_post, .text_hash = hash, .start_utc = KIT_MONDAY, .revision = text,
                                  .brand = 1u, .channel = 1u};
    week_watch_text(&kit_state, &written);
}

static void kit_online(uint32_t revision) {
    uint8_t pub_id[WEEK_WATCH_ID_BYTES] = {0};
    if (publications_key(kit_post, revision, 1u, pub_id)) week_watch_online(&kit_state, kit_post, pub_id);
}

static void kit_open(void) {
    static const uint8_t first[WEEK_WATCH_ID_BYTES] = {1};
    memset(&kit_state, 0, sizeof kit_state);
    kit_event(1u, KIT_FRIDAY, WEEK_WATCH_PUBLISHED);
    kit_name(first, "Lantern Supper", 14u);
    kit_write(1u);
    week_watch_approved(&kit_state, kit_post);
}

static uint32_t kit_count(const week_watch_mark *mark) {
    const week_watch_since since = {.post = week_watch_find(&kit_state, kit_post), .mark = mark, .now_utc = KIT_NOW};
    return week_watch_changes(&kit_state, &since, kit_changes, 8u);
}

static uint32_t kit_row(void) {
    return kit_count(week_watch_row_mark(week_watch_find(&kit_state, kit_post)));
}

static void t_a_move_and_a_move_back(ctest_t *test) {
    kit_open();
    CHECK_EQ_U64(test, kit_row(), 0u);
    kit_event(1u, KIT_FRIDAY + KIT_HOUR, WEEK_WATCH_PUBLISHED);
    CHECK_EQ_U64(test, kit_row(), 1u);
    CHECK_EQ_U64(test, kit_changes[0].kind, WEEK_WATCH_MOVED);
    kit_event(1u, KIT_FRIDAY, WEEK_WATCH_PUBLISHED);
    CHECK_EQ_U64(test, kit_row(), 0u);
    kit_event(1u, KIT_FRIDAY, WEEK_WATCH_COMPLETED);
    CHECK_EQ_U64(test, kit_row(), 0u);
}

static void t_out_of_the_week_and_into_it(ctest_t *test) {
    kit_open();
    kit_event(1u, KIT_FRIDAY + 30 * 86400, WEEK_WATCH_PUBLISHED);
    CHECK_EQ_U64(test, kit_row(), 1u);
    CHECK_EQ_U64(test, kit_changes[0].kind, WEEK_WATCH_MOVED);
    kit_event(2u, KIT_FRIDAY, WEEK_WATCH_PUBLISHED);
    CHECK_EQ_U64(test, kit_row(), 2u);
    CHECK_EQ_U64(test, kit_changes[1].kind, WEEK_WATCH_NEW);
}

static void t_only_public_events_count(ctest_t *test) {
    kit_open();
    kit_event(2u, KIT_FRIDAY, 0u);
    CHECK_EQ_U64(test, kit_row(), 0u);
    kit_event(1u, KIT_FRIDAY, 4u);
    CHECK_EQ_U64(test, kit_row(), 1u);
    CHECK_EQ_U64(test, kit_changes[0].kind, WEEK_WATCH_NOT_PUBLIC);
}

static week_watch_sum_room kit_room;

static uint32_t kit_row_at(int64_t now_utc) {
    const week_watch_post *post = week_watch_find(&kit_state, kit_post);
    return week_watch_changes(&kit_state, &(week_watch_since){.post = post, .mark = week_watch_row_mark(post), .now_utc = now_utc}, kit_changes, 8u);
}

static void t_a_change_is_named_until_the_event_has_ended(ctest_t *test) {
    kit_open();
    CHECK(test, !week_watch_sheet_sum(&kit_state, kit_post, KIT_FRIDAY + 60, &kit_room));
    kit_event(1u, KIT_FRIDAY, WEEK_WATCH_CANCELLED);
    CHECK_EQ_U64(test, kit_row_at(KIT_FRIDAY + 60), 1u);
    CHECK(test, week_watch_changed_after_yes(&kit_state, kit_post, KIT_FRIDAY + 60));
    CHECK(test, week_watch_sheet_sum(&kit_state, kit_post, KIT_FRIDAY + 60, &kit_room));
    CHECK_EQ_U64(test, kit_row_at(KIT_FRIDAY + KIT_HOUR), 1u);
    CHECK_EQ_U64(test, kit_row_at(KIT_FRIDAY + KIT_HOUR + 1), 0u);
    CHECK(test, !week_watch_changed_after_yes(&kit_state, kit_post, KIT_FRIDAY + KIT_HOUR + 1));
}

static uint8_t kit_newest(void) {
    return week_watch_find(&kit_state, kit_post)->newest;
}

static void t_only_a_new_text_beside_an_online_one_is_held(ctest_t *test) {
    kit_open();
    CHECK(test, !week_watch_held(&kit_state, kit_post));
    kit_online(1u);
    CHECK(test, !week_watch_held(&kit_state, kit_post));
    CHECK_EQ_U64(test, kit_newest(), WEEK_WATCH_NEWEST_ONLINE);
    kit_write(2u);
    CHECK(test, week_watch_held(&kit_state, kit_post));
    CHECK_EQ_U64(test, kit_newest(), WEEK_WATCH_NEWEST_HELD);
    week_watch_approved(&kit_state, kit_post);
    CHECK_EQ_U64(test, kit_newest(), WEEK_WATCH_NEWEST_WAITS);
    CHECK(test, week_watch_held(&kit_state, kit_post));
    kit_online(1u);
    CHECK_EQ_U64(test, kit_newest(), WEEK_WATCH_NEWEST_HELD);
    kit_online(2u);
    CHECK_EQ_U64(test, kit_newest(), WEEK_WATCH_NEWEST_ONLINE);
}

static void t_a_refused_or_newer_text_is_held_no_longer(ctest_t *test) {
    kit_open();
    kit_online(1u);
    kit_write(2u);
    CHECK(test, week_watch_held(&kit_state, kit_post) && week_watch_rejected(&kit_state, kit_post));
    CHECK_EQ_U64(test, kit_newest(), WEEK_WATCH_NEWEST_ONLINE);
    kit_write(3u);
    CHECK(test, week_watch_held(&kit_state, kit_post));
    kit_write(4u);
    CHECK_EQ_U64(test, kit_newest(), WEEK_WATCH_NEWEST_WAITS);
}

static uint8_t kit_sums[2][WEEK_WATCH_HASH_BYTES];

static bool kit_sum(uint32_t which) {
    if (!week_watch_sheet_sum(&kit_state, kit_post, KIT_NOW, &kit_room)) return false;
    memcpy(kit_sums[which], kit_room.sum, sizeof kit_room.sum);
    return true;
}

static bool kit_sum_differs(void) {
    return memcmp(kit_sums[0], kit_sums[1], WEEK_WATCH_HASH_BYTES) != 0;
}

static void t_a_sum_only_while_there_is_a_line(ctest_t *test) {
    kit_open();
    CHECK(test, !kit_sum(0u));
    kit_event(1u, KIT_FRIDAY + KIT_HOUR, WEEK_WATCH_PUBLISHED);
    CHECK(test, kit_sum(0u));
    kit_event(1u, KIT_FRIDAY + 2 * KIT_HOUR, WEEK_WATCH_PUBLISHED);
    CHECK(test, kit_sum(1u));
    CHECK(test, kit_sum_differs());
    kit_event(1u, KIT_FRIDAY, WEEK_WATCH_PUBLISHED);
    CHECK(test, !kit_sum(0u));
}

static void t_the_ninth_change_counts_in_the_sum(ctest_t *test) {
    kit_open();
    for (uint8_t num = 2u; num < 11u; num++) kit_event(num, KIT_FRIDAY, WEEK_WATCH_PUBLISHED);
    CHECK_EQ_U64(test, kit_row(), 9u);
    CHECK(test, kit_sum(0u));
    kit_event(10u, KIT_FRIDAY + KIT_HOUR, WEEK_WATCH_PUBLISHED);
    CHECK_EQ_U64(test, kit_row(), 9u);
    CHECK(test, kit_sum(1u));
    CHECK(test, kit_sum_differs());
}

static void t_the_online_text_keeps_its_row_until_the_new_one_is_online(ctest_t *test) {
    kit_open();
    kit_online(1u);
    kit_event(1u, KIT_FRIDAY + KIT_HOUR, WEEK_WATCH_PUBLISHED);
    kit_write(2u);
    CHECK_EQ_U64(test, kit_row(), 1u);
    week_watch_approved(&kit_state, kit_post);
    CHECK_EQ_U64(test, kit_row(), 1u);
    kit_online(1u);
    CHECK_EQ_U64(test, kit_row(), 0u);
}

static void t_a_rejected_new_text_leaves_the_online_one_watched(ctest_t *test) {
    kit_open();
    kit_online(1u);
    kit_event(1u, KIT_FRIDAY + KIT_HOUR, WEEK_WATCH_PUBLISHED);
    kit_write(2u);
    week_watch_approved(&kit_state, kit_post);
    CHECK(test, week_watch_rejected(&kit_state, kit_post));
    CHECK_EQ_U64(test, kit_row(), 1u);
    kit_online(1u);
    CHECK_EQ_U64(test, kit_row(), 1u);
}

static void t_a_rejected_text_that_was_never_online_is_watched_no_longer(ctest_t *test) {
    kit_open();
    CHECK(test, !week_watch_rejected(&kit_state, kit_post));
    CHECK(test, week_watch_find(&kit_state, kit_post) == NULL);
    CHECK(test, !week_watch_rejected(&kit_state, kit_post));
}

static void t_an_unchanged_text_keeps_the_mark_and_a_removal_is_told(ctest_t *test) {
    static const uint8_t first[WEEK_WATCH_ID_BYTES] = {1};
    kit_open();
    kit_event(1u, KIT_FRIDAY + KIT_HOUR, WEEK_WATCH_PUBLISHED);
    kit_write(1u);
    CHECK_EQ_U64(test, kit_row(), 1u);
    kit_remove(first);
    CHECK_EQ_U64(test, kit_row(), 1u);
    CHECK_EQ_U64(test, kit_changes[0].kind, WEEK_WATCH_REMOVED);
    week_watch_drop(&kit_state, kit_post);
    CHECK(test, week_watch_find(&kit_state, kit_post) == NULL);
}

static void t_an_event_pushed_out_is_never_removed(ctest_t *test) {
    static const uint8_t first[WEEK_WATCH_ID_BYTES] = {1};
    kit_open();
    for (uint16_t num = 2u; num < 2u + WEEK_WATCH_EVENTS; num++) {
        kit_event(num, KIT_MONDAY - KIT_HOUR, WEEK_WATCH_PUBLISHED);
    }
    CHECK_EQ_U64(test, kit_row(), 1u);
    CHECK_EQ_U64(test, kit_changes[0].kind, WEEK_WATCH_UNWATCHED);
    kit_remove(first);
    CHECK_EQ_U64(test, kit_row(), 1u);
    CHECK_EQ_U64(test, kit_changes[0].kind, WEEK_WATCH_REMOVED);
}

static bool kit_write_post(uint8_t num, int64_t start_utc) {
    uint8_t post_id[WEEK_WATCH_ID_BYTES] = {num, 1u};
    uint8_t hash[WEEK_WATCH_HASH_BYTES] = {num};
    week_watch_written written = {.post_id = post_id, .text_hash = hash, .start_utc = start_utc, .revision = 1u,
                                  .brand = 1u, .channel = 1u};
    week_watch_text(&kit_state, &written);
    return week_watch_find(&kit_state, post_id) != NULL;
}

static void t_a_thirty_third_current_post_is_said(ctest_t *test) {
    uint8_t post_id[WEEK_WATCH_ID_BYTES];
    memset(&kit_state, 0, sizeof kit_state);
    CHECK(test, kit_write_post(0u, KIT_MONDAY - 86400));
    for (uint8_t num = 1u; num < WEEK_WATCH_POSTS; num++) CHECK(test, kit_write_post(num, KIT_MONDAY));
    CHECK(test, week_watch_full(&kit_state, KIT_NOW));
    CHECK(test, !kit_write_post(WEEK_WATCH_POSTS, KIT_MONDAY));
    CHECK_EQ_U64(test, week_watch_left_out_count(&kit_state, post_id), 1u);
    CHECK_EQ_U64(test, post_id[0], WEEK_WATCH_POSTS);
    CHECK(test, week_watch_is_left_out(&kit_state, post_id));
}

static void t_a_passed_week_makes_room(ctest_t *test) {
    uint8_t post_id[WEEK_WATCH_ID_BYTES];
    memset(&kit_state, 0, sizeof kit_state);
    CHECK(test, kit_write_post(0u, KIT_MONDAY - 86400));
    for (uint8_t num = 1u; num < WEEK_WATCH_POSTS; num++) CHECK(test, kit_write_post(num, KIT_MONDAY));
    CHECK(test, !week_watch_expire(&kit_state, KIT_MONDAY + 5 * 86400, post_id));
    CHECK(test, week_watch_expire(&kit_state, KIT_MONDAY + 6 * 86400, post_id));
    CHECK_EQ_U64(test, post_id[0], 0u);
    CHECK(test, !week_watch_full(&kit_state, KIT_MONDAY + 6 * 86400));
    CHECK(test, kit_write_post(WEEK_WATCH_POSTS + 1u, KIT_MONDAY));
}

CTEST_SUITE("week_watch",
            {"a_change_is_named_until_the_event_has_ended", t_a_change_is_named_until_the_event_has_ended},
            {"only_a_new_text_beside_an_online_one_is_held", t_only_a_new_text_beside_an_online_one_is_held},
            {"a_refused_or_newer_text_is_held_no_longer", t_a_refused_or_newer_text_is_held_no_longer},
            {"a_sum_only_while_there_is_a_line", t_a_sum_only_while_there_is_a_line},
            {"the_ninth_change_counts_in_the_sum", t_the_ninth_change_counts_in_the_sum},
            {"a_passed_week_makes_room", t_a_passed_week_makes_room},
            {"a_thirty_third_current_post_is_said",
             t_a_thirty_third_current_post_is_said},
             {"an_event_pushed_out_is_never_removed", t_an_event_pushed_out_is_never_removed},
             {"a_move_and_a_move_back", t_a_move_and_a_move_back},
            {"out_of_the_week_and_into_it", t_out_of_the_week_and_into_it},
            {"only_public_events_count", t_only_public_events_count},
            {"the_online_text_keeps_its_row_until_the_new_one_is_online",
             t_the_online_text_keeps_its_row_until_the_new_one_is_online},
            {"a_rejected_new_text_leaves_the_online_one_watched", t_a_rejected_new_text_leaves_the_online_one_watched},
            {"a_rejected_text_that_was_never_online_is_watched_no_longer", t_a_rejected_text_that_was_never_online_is_watched_no_longer},
            {"an_unchanged_text_keeps_the_mark_and_a_removal_is_told",
             t_an_unchanged_text_keeps_the_mark_and_a_removal_is_told})
