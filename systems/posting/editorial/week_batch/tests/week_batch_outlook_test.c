#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/week_batch/tests/week_batch_bench.h"

enum { OUTLOOK_MONDAY = 20619, OUTLOOK_DAY = 86400, OUTLOOK_HOUR = 3600 };

static posts_state outlook_posts;
static rules_state outlook_rules;
static rules_state outlook_room;
static week_batch_state outlook_batch;
static publications_book outlook_pubs;
static schedule_state outlook_schedule;

static int64_t outlook_at(int32_t day, int64_t hour) {
    return ((int64_t)OUTLOOK_MONDAY + day) * OUTLOOK_DAY + hour * OUTLOOK_HOUR;
}

static void outlook_open(ctest_t *test, uint8_t limit) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_cadence_set rhythm = {.lead_s = 3600u, .max_per_day = limit, .channel = 1u, .pref_hour = 9u};
    posts_init(&outlook_posts);
    rules_state_init(&outlook_rules);
    week_batch_init(&outlook_batch);
    memset(&outlook_pubs, 0, sizeof outlook_pubs);
    schedule_init(&outlook_schedule);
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
                              .pubs = &outlook_pubs, .schedule = &outlook_schedule, .post_id = post_id};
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

static void outlook_send(ctest_t *test, uint32_t num, uint8_t state, int64_t due_utc) {
    publications_record *record = &outlook_pubs.records[outlook_pubs.count];
    memset(record, 0, sizeof *record);
    week_batch_bench_post_id(record->post_id, num);
    record->revision = 1u;
    record->channel = 1u;
    record->state = state;
    record->due_utc = due_utc;
    CHECK(test, publications_key(record->post_id, record->revision, record->channel, record->pub_id));
    outlook_pubs.count += 1u;
}

static void outlook_taken_day(ctest_t *test) {
    outlook_open(test, 1u);
    outlook_add(1u, EDITORIAL_POST_APPROVED_STATE, outlook_at(3, 18));
    outlook_add(2u, EDITORIAL_POST_SCHEDULED_STATE, outlook_at(3, 18));
    outlook_posts.entries[1].due_utc = outlook_at(3, 9);
    outlook_release(test);
}

static int64_t outlook_due_of_first(void) {
    return outlook_see(1u, NULL, 0u, outlook_at(2, 1)).due_utc;
}

static void t_outlook_failed_post_leaves_its_day_free(ctest_t *test) {
    outlook_taken_day(test);
    CHECK_EQ_I64(test, outlook_due_of_first(), outlook_at(2, 9));
    outlook_send(test, 2u, EDITORIAL_PUB_FAILED_STATE, outlook_at(3, 9));
    outlook_add(3u, EDITORIAL_POST_SCHEDULED_STATE, outlook_at(3, 18));
    outlook_posts.entries[2].due_utc = outlook_at(2, 9);
    CHECK_EQ_I64(test, outlook_due_of_first(), outlook_at(3, 9));
}

static void outlook_fold_planned(ctest_t *test, uint32_t num, int64_t due_utc) {
    editorial_post_approved approved = {.revision = 1u, .person = 1u, .content_hash = {1u}};
    editorial_post_scheduled planned = {.due_utc = due_utc, .revision = 1u, .channel = 1u};
    ev_head head = {.kind = EDITORIAL_POST_APPROVED, .len = sizeof approved, .seq = 1u};
    week_batch_bench_post_id(approved.post_id, num);
    week_batch_bench_post_id(planned.post_id, num);
    CHECK(test, schedule_fold(&outlook_schedule, &head, &approved));
    head = (ev_head){.kind = EDITORIAL_POST_SCHEDULED, .len = sizeof planned, .seq = 2u};
    CHECK(test, schedule_fold(&outlook_schedule, &head, &planned));
}

static void t_outlook_missed_post_leaves_its_day_free(ctest_t *test) {
    schedule_missed_item item = {.due_utc = outlook_at(3, 9), .revision = 1u, .channel = 1u};
    outlook_taken_day(test);
    outlook_fold_planned(test, 2u, outlook_at(3, 9));
    outlook_add(3u, EDITORIAL_POST_SCHEDULED_STATE, outlook_at(3, 18));
    outlook_posts.entries[2].due_utc = outlook_at(2, 9);
    week_batch_bench_post_id(item.post_id, 2u);
    CHECK_EQ_U64(test, outlook_see(1u, NULL, 0u, outlook_at(2, 1)).kind, WEEK_BATCH_OUTLOOK_NO_TIME);
    CHECK(test, schedule_mark_missed(&outlook_schedule, &item));
    CHECK_EQ_I64(test, outlook_due_of_first(), outlook_at(3, 9));
}

static void t_outlook_sent_post_takes_its_day(ctest_t *test) {
    outlook_open(test, 1u);
    outlook_add(1u, EDITORIAL_POST_APPROVED_STATE, outlook_at(3, 18));
    outlook_release(test);
    CHECK_EQ_I64(test, outlook_due_of_first(), outlook_at(3, 9));
    outlook_send(test, 9u, EDITORIAL_PUB_LIVE_STATE, outlook_at(3, 9));
    CHECK_EQ_I64(test, outlook_due_of_first(), outlook_at(2, 9));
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

CTEST_SUITE("week_batch_outlook",
            {"held_tells_counts_and_latest", t_outlook_held_tells_counts_and_latest},
            {"last_approval_plans_every_post", t_outlook_last_approval_plans_every_post},
            {"late_approvals_share_the_free_days", t_outlook_late_approvals_share_the_free_days},
            {"quiet_and_planned_days_are_not_free", t_outlook_quiet_and_planned_days_are_not_free},
            {"failed_post_leaves_its_day_free", t_outlook_failed_post_leaves_its_day_free},
            {"missed_post_leaves_its_day_free", t_outlook_missed_post_leaves_its_day_free},
            {"sent_post_takes_its_day", t_outlook_sent_post_takes_its_day},
            {"says_nothing_without_a_batch", t_outlook_says_nothing_without_a_batch})
