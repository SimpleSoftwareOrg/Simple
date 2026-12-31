#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/week_batch/tests/week_batch_bench.h"
#include "systems/posting/editorial/week_batch/week_batch.h"

enum { LATE_MONDAY = 20619, LATE_DAY = 86400, LATE_HOUR = 3600, LATE_ROOM = 64 };

static posts_state late_posts;
static rules_state late_rules;
static rules_state late_plan_room;
static week_batch_state late_batch;
static posting_content_state late_content;
static _Alignas(16) unsigned char late_place[LATE_ROOM];
static uint16_t late_kind;
static int64_t late_due;
static uint32_t late_scheduled;
static uint32_t late_released;

static int64_t late_at(int32_t day, int64_t hour) {
    return ((int64_t)LATE_MONDAY + day) * LATE_DAY + hour * LATE_HOUR;
}

static unsigned char *late_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    (void)out;
    late_kind = kind;
    return length > sizeof late_place ? NULL : late_place;
}

static void late_commit(ev_out *out) {
    editorial_post_scheduled event;
    (void)out;
    late_released += late_kind == EDITORIAL_WEEK_BATCH_RELEASED ? 1u : 0u;
    if (late_kind != EDITORIAL_POST_SCHEDULED) return;
    late_scheduled += 1u;
    memcpy(&event, late_place, sizeof event);
    late_due = event.due_utc;
}

static void *late_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof late_plan_room;
    return &late_plan_room;
}

static void late_add(uint32_t num, uint8_t state, int64_t updated_us) {
    posts_entry *entry = &late_posts.entries[late_posts.count];
    memset(entry, 0, sizeof *entry);
    week_batch_bench_post_id(entry->post_id, num);
    week_batch_bench_post_id(entry->event_id, 100u + num);
    entry->channel = 1u;
    entry->state = state;
    entry->event_start_utc = late_at(4, 18);
    entry->revision = 1u;
    entry->updated_us = updated_us;
    entry->updated_seq = 10u + num;
    late_posts.count += 1u;
}

static void late_open(ctest_t *test) {
    const rules_zone_set zone = {.std_offset_s = 0};
    const rules_cadence_set rhythm = {.lead_s = 3600u, .max_per_day = 1u, .channel = 1u, .pref_hour = 9u};
    const editorial_week_batch_released left = {.week_day = LATE_MONDAY, .total = 1, .channel = 1};
    const ev_head head = {.kind = EDITORIAL_WEEK_BATCH_RELEASED, .len = sizeof left};
    posts_init(&late_posts);
    rules_state_init(&late_rules);
    week_batch_init(&late_batch);
    memset(&late_content, 0, sizeof late_content);
    late_due = 0;
    late_scheduled = 0u;
    late_released = 0u;
    CHECK_EQ_U64(test, rules_apply_zone(&late_rules, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&late_rules, &rhythm), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_week_batch(&late_rules, 1u, 1u), RULES_OK);
    CHECK(test, week_batch_fold(&late_batch, &head, &left));
}

static const ev_out_ops late_out_ops = {.reserve = late_reserve, .commit = late_commit, .scratch = late_scratch};

static int64_t late_approve(uint32_t num, int64_t now_us) {
    const ev_view_read reads[4] = {{.state = &late_posts, .bytes = sizeof late_posts},
                                   {.state = &late_rules, .bytes = sizeof late_rules},
                                   {.state = &late_batch, .bytes = sizeof late_batch},
                                   {.state = &late_content, .bytes = sizeof late_content}};
    const ev_view view = {.reads = reads, .read_count = 4};
    const ev_head head = {.len = sizeof(editorial_post_approved), .kind = EDITORIAL_POST_APPROVED, .time_us = now_us, .seq = 100u};
    ev_out out = {.ops = &late_out_ops};
    editorial_post_approved event = {.revision = 1u, .person = 7u};
    week_batch_bench_post_id(event.post_id, num);
    for (uint16_t index = 0u; index < week_batch_module.handler_count; index++) {
        if (week_batch_module.handlers[index].kind == EDITORIAL_POST_APPROVED) {
            week_batch_module.handlers[index].handle(&view, &head, (const unsigned char *)&event, &out);
        }
    }
    return late_due;
}

static void t_a_late_approval_alone_takes_the_nearest_day(ctest_t *test) {
    const int64_t now_us = late_at(1, 1) * 1000000;
    late_open(test);
    late_add(1u, EDITORIAL_POST_DRAFT, 5);
    CHECK_EQ_I64(test, late_approve(1u, now_us), late_at(4, 9));
}

static void t_a_post_approved_before_it_in_the_same_step_keeps_its_day(ctest_t *test) {
    const int64_t now_us = late_at(1, 1) * 1000000;
    late_open(test);
    late_add(1u, EDITORIAL_POST_APPROVED_STATE, now_us);
    late_add(2u, EDITORIAL_POST_DRAFT, 5);
    CHECK_EQ_I64(test, late_approve(2u, now_us), late_at(3, 9));
}

static void t_two_approved_before_it_keep_their_days(ctest_t *test) {
    const int64_t now_us = late_at(1, 1) * 1000000;
    late_open(test);
    late_add(2u, EDITORIAL_POST_APPROVED_STATE, now_us);
    late_add(1u, EDITORIAL_POST_APPROVED_STATE, now_us);
    late_add(3u, EDITORIAL_POST_DRAFT, 5);
    CHECK_EQ_I64(test, late_approve(3u, now_us), late_at(2, 9));
}

static void t_an_approval_of_an_earlier_step_holds_no_day(ctest_t *test) {
    const int64_t now_us = late_at(1, 1) * 1000000;
    late_open(test);
    late_add(1u, EDITORIAL_POST_APPROVED_STATE, now_us - 1);
    late_add(2u, EDITORIAL_POST_DRAFT, 5);
    CHECK_EQ_I64(test, late_approve(2u, now_us), late_at(4, 9));
}

static void late_add_week(uint32_t num, uint8_t channel, int32_t week, uint8_t state) {
    late_add(num, state, 5);
    late_posts.entries[late_posts.count - 1u].channel = channel;
    late_posts.entries[late_posts.count - 1u].event_start_utc = late_at(4 + 7 * week, 18);
}

static void late_open_two_channels(ctest_t *test, int32_t open_weeks) {
    const rules_cadence_set shut = {.lead_s = 3600u, .max_per_day = 1u, .channel = 1u, .pref_hour = 9u, .quiet_weekdays = 0x7f};
    const rules_cadence_set open = {.lead_s = 3600u, .max_per_day = 1u, .channel = 2u, .pref_hour = 9u};
    late_open(test);
    CHECK_EQ_U64(test, rules_apply_cadence(&late_rules, &shut), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&late_rules, &open), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_week_batch(&late_rules, 2u, 1u), RULES_OK);
    late_add_week(1u, 1u, 1, EDITORIAL_POST_APPROVED_STATE);
    late_add_week(2u, 1u, 2, EDITORIAL_POST_APPROVED_STATE);
    for (int32_t week = 1; week <= open_weeks; week++) late_add_week(20u + (uint32_t)week, 2u, week, EDITORIAL_POST_APPROVED_STATE);
}

static void t_a_week_past_the_sixteenth_release_sends_only_the_posts_it_has(ctest_t *test) {
    late_open_two_channels(test, 14);
    late_add_week(35u, 2u, 15, EDITORIAL_POST_DRAFT);
    (void)late_approve(35u, late_at(1, 1) * 1000000);
    CHECK_EQ_U64(test, late_released, 16);
    CHECK_EQ_U64(test, late_scheduled, 15);
}

static void t_a_week_past_the_sixteenth_release_fills_the_places_left(ctest_t *test) {
    late_open_two_channels(test, 14);
    late_add_week(35u, 2u, 15, EDITORIAL_POST_APPROVED_STATE);
    late_add_week(36u, 2u, 15, EDITORIAL_POST_APPROVED_STATE);
    late_add_week(37u, 2u, 15, EDITORIAL_POST_DRAFT);
    (void)late_approve(37u, late_at(1, 1) * 1000000);
    CHECK_EQ_U64(test, late_released, 16);
    CHECK_EQ_U64(test, late_scheduled, 16);
}

static void late_hold_back(uint32_t index) {
    posting_content_post *row = &late_content.posts[index];
    memcpy(row->post_id, late_posts.entries[index].post_id, EDITORIAL_ID_BYTES);
    row->used = 1u;
    row->held = 1u;
}

static void t_a_text_that_is_held_back_takes_no_day_of_its_week(ctest_t *test) {
    late_open(test);
    late_add_week(1u, 1u, 1, EDITORIAL_POST_APPROVED_STATE);
    late_add_week(2u, 1u, 1, EDITORIAL_POST_DRAFT);
    late_hold_back(0u);
    CHECK_EQ_I64(test, late_approve(2u, late_at(1, 1) * 1000000), late_at(11, 9));
    CHECK_EQ_U64(test, late_released, 1);
    CHECK_EQ_U64(test, late_scheduled, 1);
}

static void t_a_week_with_nothing_but_a_held_back_text_is_not_released(ctest_t *test) {
    late_open(test);
    late_add_week(1u, 1u, 1, EDITORIAL_POST_APPROVED_STATE);
    late_add_week(2u, 1u, 2, EDITORIAL_POST_DRAFT);
    late_hold_back(0u);
    CHECK_EQ_I64(test, late_approve(2u, late_at(1, 1) * 1000000), late_at(18, 9));
    CHECK_EQ_U64(test, late_released, 1);
    CHECK_EQ_U64(test, late_scheduled, 1);
}

CTEST_SUITE("week_batch_late",
            {"a_late_approval_alone_takes_the_nearest_day", t_a_late_approval_alone_takes_the_nearest_day},
            {"a_post_approved_before_it_in_the_same_step_keeps_its_day", t_a_post_approved_before_it_in_the_same_step_keeps_its_day},
            {"two_approved_before_it_keep_their_days", t_two_approved_before_it_keep_their_days},
            {"an_approval_of_an_earlier_step_holds_no_day", t_an_approval_of_an_earlier_step_holds_no_day},
            {"a_week_past_the_sixteenth_release_sends_only_the_posts_it_has",
             t_a_week_past_the_sixteenth_release_sends_only_the_posts_it_has},
            {"a_text_that_is_held_back_takes_no_day_of_its_week", t_a_text_that_is_held_back_takes_no_day_of_its_week},
            {"a_week_with_nothing_but_a_held_back_text_is_not_released", t_a_week_with_nothing_but_a_held_back_text_is_not_released},
            {"a_week_past_the_sixteenth_release_fills_the_places_left", t_a_week_past_the_sixteenth_release_fills_the_places_left})
