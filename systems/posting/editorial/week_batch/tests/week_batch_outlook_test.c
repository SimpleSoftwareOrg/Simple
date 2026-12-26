#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/week_batch/tests/week_batch_bench.h"

enum { OUTLOOK_MONDAY = 20619, OUTLOOK_DAY = 86400, OUTLOOK_HOUR = 3600 };

static posts_state outlook_posts;
static rules_state outlook_rules;
static rules_state outlook_room;
static week_batch_state outlook_batch;

static int64_t outlook_at(int32_t day, int64_t hour) {
    return ((int64_t)OUTLOOK_MONDAY + day) * OUTLOOK_DAY + hour * OUTLOOK_HOUR;
}

static void outlook_open(ctest_t *test, uint8_t limit) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_cadence_set rhythm = {.lead_s = 3600u, .max_per_day = limit, .channel = 1u, .pref_hour = 9u};
    posts_init(&outlook_posts);
    rules_state_init(&outlook_rules);
    week_batch_init(&outlook_batch);
    CHECK_EQ_U64(test, rules_apply_zone(&outlook_rules, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&outlook_rules, &rhythm), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_week_batch(&outlook_rules, 1u, 1u), RULES_OK);
}

static void outlook_add(uint32_t num, uint8_t state, int64_t start_utc) {
    posts_entry *entry = &outlook_posts.entries[outlook_posts.count];
    memset(entry, 0, sizeof *entry);
    week_batch_bench_post_id(entry->post_id, num);
    week_batch_bench_post_id(entry->event_id, 100u + num);
    entry->channel = 1u;
    entry->state = state;
    entry->event_start_utc = start_utc;
    entry->revision = 1u;
    entry->updated_us = outlook_at(0, 0) * 1000000;
    outlook_posts.count += 1u;
}

static week_batch_outlook outlook_see(uint32_t num, const uint8_t (*approved)[EDITORIAL_ID_BYTES], uint32_t count,
                                      int64_t now_utc) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    week_batch_query query = {.posts = &outlook_posts, .rules = &outlook_rules, .batch = &outlook_batch,
                              .post_id = post_id};
    week_batch_approvals approvals = {.post_ids = approved, .room = &outlook_room, .now_us = now_utc * 1000000,
                                      .count = count};
    week_batch_outlook out;
    week_batch_bench_post_id(post_id, num);
    week_batch_outlook_of(&query, &approvals, &out);
    return out;
}

static void outlook_release(ctest_t *test) {
    editorial_week_batch_released event = {.week_day = OUTLOOK_MONDAY, .total = 1, .channel = 1};
    ev_head head = {.kind = EDITORIAL_WEEK_BATCH_RELEASED, .len = sizeof event};
    CHECK(test, week_batch_fold(&outlook_batch, &head, &event));
}

static void t_outlook_held_tells_counts_and_latest(ctest_t *test) {
    week_batch_outlook out;
    outlook_open(test, 4u);
    outlook_add(1u, EDITORIAL_POST_APPROVED_STATE, outlook_at(2, 18));
    outlook_add(2u, EDITORIAL_POST_DRAFT, outlook_at(3, 18));
    out = outlook_see(1u, NULL, 0u, outlook_at(0, 1));
    CHECK_EQ_U64(test, out.kind, WEEK_BATCH_OUTLOOK_HELD);
    CHECK_EQ_U64(test, out.counts.approved, 1);
    CHECK_EQ_U64(test, out.counts.total, 2);
    CHECK_EQ_I64(test, out.latest_utc, outlook_at(2, 17));
}

static void t_outlook_last_approval_plans_every_post(ctest_t *test) {
    uint8_t ids[2][EDITORIAL_ID_BYTES];
    week_batch_outlook out;
    outlook_open(test, 1u);
    outlook_add(1u, EDITORIAL_POST_DRAFT, outlook_at(3, 18));
    outlook_add(2u, EDITORIAL_POST_DRAFT, outlook_at(3, 18));
    week_batch_bench_post_id(ids[0], 1u);
    week_batch_bench_post_id(ids[1], 2u);
    CHECK_EQ_U64(test, outlook_see(1u, ids, 1u, outlook_at(0, 1)).kind, WEEK_BATCH_OUTLOOK_HELD);
    out = outlook_see(1u, ids, 2u, outlook_at(0, 1));
    CHECK_EQ_U64(test, out.kind, WEEK_BATCH_OUTLOOK_PLANNED);
    CHECK_EQ_I64(test, out.due_utc, outlook_at(3, 9));
    out = outlook_see(2u, ids, 2u, outlook_at(0, 1));
    CHECK_EQ_U64(test, out.kind, WEEK_BATCH_OUTLOOK_PLANNED);
    CHECK_EQ_I64(test, out.due_utc, outlook_at(2, 9));
}

static void t_outlook_late_approvals_share_the_free_days(ctest_t *test) {
    uint8_t ids[3][EDITORIAL_ID_BYTES];
    outlook_open(test, 1u);
    for (uint32_t num = 1u; num <= 3u; num++) {
        outlook_add(num, EDITORIAL_POST_DRAFT, outlook_at(3, 18));
        week_batch_bench_post_id(ids[num - 1u], num);
    }
    outlook_release(test);
    CHECK_EQ_I64(test, outlook_see(1u, ids, 3u, outlook_at(2, 1)).due_utc, outlook_at(3, 9));
    CHECK_EQ_I64(test, outlook_see(2u, ids, 3u, outlook_at(2, 1)).due_utc, outlook_at(2, 9));
    CHECK_EQ_U64(test, outlook_see(3u, ids, 3u, outlook_at(2, 1)).kind, WEEK_BATCH_OUTLOOK_NO_TIME);
}

static void t_outlook_quiet_and_planned_days_are_not_free(ctest_t *test) {
    rules_quiet_date_set quiet = {.local_day = OUTLOOK_MONDAY + 2};
    outlook_open(test, 1u);
    outlook_add(1u, EDITORIAL_POST_APPROVED_STATE, outlook_at(3, 18));
    outlook_add(2u, EDITORIAL_POST_SCHEDULED_STATE, outlook_at(3, 18));
    outlook_posts.entries[1].due_utc = outlook_at(3, 9);
    outlook_release(test);
    CHECK_EQ_I64(test, outlook_see(1u, NULL, 0u, outlook_at(2, 1)).due_utc, outlook_at(2, 9));
    CHECK_EQ_U64(test, rules_apply_quiet_date_add(&outlook_rules, &quiet), RULES_OK);
    CHECK_EQ_U64(test, outlook_see(1u, NULL, 0u, outlook_at(2, 1)).kind, WEEK_BATCH_OUTLOOK_NO_TIME);
}

static void t_outlook_says_nothing_without_a_batch(ctest_t *test) {
    week_batch_outlook out;
    week_batch_approvals approvals = {.now_us = 0};
    outlook_open(test, 4u);
    outlook_add(1u, EDITORIAL_POST_SCHEDULED_STATE, outlook_at(2, 18));
    outlook_add(2u, EDITORIAL_POST_APPROVED_STATE, outlook_at(2, 18));
    CHECK_EQ_U64(test, outlook_see(1u, NULL, 0u, outlook_at(0, 1)).kind, WEEK_BATCH_OUTLOOK_NONE);
    CHECK_EQ_U64(test, outlook_see(9u, NULL, 0u, outlook_at(0, 1)).kind, WEEK_BATCH_OUTLOOK_NONE);
    CHECK_EQ_U64(test, outlook_see(2u, NULL, 1u, outlook_at(0, 1)).kind, WEEK_BATCH_OUTLOOK_NONE);
    CHECK_EQ_U64(test, rules_apply_week_batch(&outlook_rules, 1u, 0u), RULES_OK);
    CHECK_EQ_U64(test, outlook_see(2u, NULL, 0u, outlook_at(0, 1)).kind, WEEK_BATCH_OUTLOOK_NONE);
    memset(&out, 1, sizeof out);
    week_batch_outlook_of(NULL, &approvals, &out);
    CHECK_EQ_U64(test, out.kind, WEEK_BATCH_OUTLOOK_NONE);
    week_batch_outlook_of(NULL, &approvals, NULL);
}

static void outlook_lead(ctest_t *test, uint32_t days) {
    rules_cadence_set rhythm = {.lead_s = days * OUTLOOK_DAY, .max_per_day = 1u, .channel = 1u, .pref_hour = 9u};
    CHECK_EQ_U64(test, rules_apply_cadence(&outlook_rules, &rhythm), RULES_OK);
}

static week_batch_turn outlook_turn(uint32_t num, uint8_t listed) {
    uint8_t own[1][EDITORIAL_ID_BYTES];
    week_batch_turn turn = {.listed = listed, .has_time = 1u};
    week_batch_outlook alone;
    week_batch_bench_post_id(own[0], num);
    alone = outlook_see(num, own, 1u, outlook_at(1, 1));
    memcpy(turn.post_id, own[0], EDITORIAL_ID_BYTES);
    turn.wanted_utc = alone.kind == WEEK_BATCH_OUTLOOK_HELD ? alone.whole_utc : alone.due_utc;
    turn.shown_day = rules_local_day(&outlook_rules.zone, turn.wanted_utc);
    return turn;
}

static void outlook_take(week_batch_turn turns[2]) {
    static uint8_t ids[2][EDITORIAL_ID_BYTES];
    const week_batch_query query = {.posts = &outlook_posts, .rules = &outlook_rules, .batch = &outlook_batch};
    const week_batch_approvals approvals = {.room = &outlook_room, .now_us = outlook_at(1, 1) * 1000000};
    const week_batch_turns asked = {.turns = turns, .post_ids = ids, .count = 2u};
    week_batch_take_turns(&query, &approvals, &asked);
}

static void outlook_two(ctest_t *test, int32_t first_day, int32_t second_day) {
    outlook_open(test, 1u);
    outlook_add(1u, EDITORIAL_POST_DRAFT, outlook_at(first_day, 18));
    outlook_add(2u, EDITORIAL_POST_DRAFT, outlook_at(second_day, 18));
}

static void t_turns_the_first_listed_keeps_the_time_and_the_other_goes_later(ctest_t *test) {
    week_batch_turn turns[2];
    outlook_two(test, 4, 4);
    outlook_lead(test, 3u);
    outlook_release(test);
    turns[0] = outlook_turn(2u, 0u);
    turns[1] = outlook_turn(1u, 1u);
    CHECK_EQ_I64(test, turns[0].wanted_utc, turns[1].wanted_utc);
    outlook_take(turns);
    CHECK_EQ_U64(test, turns[0].listed, 0u);
    CHECK(test, turns[0].is_moved == 0u && turns[0].out == WEEK_BATCH_OUT_NOT);
    CHECK(test, turns[1].is_moved == 1u && turns[1].out == WEEK_BATCH_OUT_NOT);
}

static void t_turns_nobody_goes_out_sooner_than_shown(ctest_t *test) {
    week_batch_turn turns[2];
    outlook_two(test, 4, 4);
    outlook_release(test);
    turns[0] = outlook_turn(1u, 0u);
    turns[1] = outlook_turn(2u, 1u);
    outlook_take(turns);
    CHECK_EQ_U64(test, turns[0].out, WEEK_BATCH_OUT_NOT);
    CHECK_EQ_U64(test, turns[1].out, WEEK_BATCH_OUT_SOONER);
}

static void t_turns_the_earlier_time_comes_first(ctest_t *test) {
    week_batch_turn turns[2];
    outlook_two(test, 4, 3);
    outlook_release(test);
    turns[0] = outlook_turn(1u, 0u);
    turns[1] = outlook_turn(2u, 1u);
    CHECK(test, turns[1].wanted_utc < turns[0].wanted_utc);
    outlook_take(turns);
    CHECK(test, turns[0].listed == 1u && turns[1].listed == 0u);
    CHECK(test, turns[0].is_moved == 0u && turns[1].is_moved == 0u);
}

static void t_turns_no_time_left_is_out(ctest_t *test) {
    week_batch_turn turns[2];
    outlook_two(test, 1, 1);
    outlook_release(test);
    turns[0] = outlook_turn(1u, 0u);
    turns[1] = outlook_turn(2u, 1u);
    outlook_take(turns);
    CHECK(test, turns[0].out == WEEK_BATCH_OUT_NOT && turns[0].is_moved == 0u);
    CHECK_EQ_U64(test, turns[1].out, WEEK_BATCH_OUT_NO_TIME);
}

static void t_turns_posts_of_one_batch_do_not_compete(ctest_t *test) {
    week_batch_turn turns[2];
    outlook_two(test, 4, 4);
    turns[0] = outlook_turn(2u, 0u);
    turns[1] = outlook_turn(1u, 1u);
    CHECK(test, turns[0].wanted_utc != 0 && turns[0].wanted_utc != turns[1].wanted_utc);
    outlook_take(turns);
    for (uint32_t index = 0u; index < 2u; index++) CHECK(test, turns[index].is_moved == 0u && turns[index].out == WEEK_BATCH_OUT_NOT);
}

CTEST_SUITE("week_batch_outlook",
            {"held_tells_counts_and_latest", t_outlook_held_tells_counts_and_latest},
            {"last_approval_plans_every_post", t_outlook_last_approval_plans_every_post},
            {"late_approvals_share_the_free_days", t_outlook_late_approvals_share_the_free_days},
            {"quiet_and_planned_days_are_not_free", t_outlook_quiet_and_planned_days_are_not_free},
            {"says_nothing_without_a_batch", t_outlook_says_nothing_without_a_batch},
            {"turns_the_first_listed_keeps_the_time_and_the_other_goes_later", t_turns_the_first_listed_keeps_the_time_and_the_other_goes_later},
            {"turns_the_earlier_time_comes_first", t_turns_the_earlier_time_comes_first},
            {"turns_nobody_goes_out_sooner_than_shown", t_turns_nobody_goes_out_sooner_than_shown},
            {"turns_no_time_left_is_out", t_turns_no_time_left_is_out},
            {"turns_posts_of_one_batch_do_not_compete", t_turns_posts_of_one_batch_do_not_compete})
