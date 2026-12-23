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
    if (late_kind != EDITORIAL_POST_SCHEDULED) return;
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
    CHECK_EQ_U64(test, rules_apply_zone(&late_rules, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&late_rules, &rhythm), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_week_batch(&late_rules, 1u, 1u), RULES_OK);
    CHECK(test, week_batch_fold(&late_batch, &head, &left));
}

static int64_t late_approve(uint32_t num, int64_t now_us) {
    const ev_view_read reads[4] = {{.state = &late_posts, .bytes = sizeof late_posts},
                                   {.state = &late_rules, .bytes = sizeof late_rules},
                                   {.state = &late_batch, .bytes = sizeof late_batch},
                                   {.state = &late_content, .bytes = sizeof late_content}};
    const ev_view view = {.reads = reads, .read_count = 4};
    const ev_head head = {.len = sizeof(editorial_post_approved), .kind = EDITORIAL_POST_APPROVED, .time_us = now_us, .seq = 100u};
    ev_out out = {.reserve = late_reserve, .commit = late_commit, .scratch = late_scratch};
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

CTEST_SUITE("week_batch_late",
            {"a_late_approval_alone_takes_the_nearest_day", t_a_late_approval_alone_takes_the_nearest_day},
            {"a_post_approved_before_it_in_the_same_step_keeps_its_day", t_a_post_approved_before_it_in_the_same_step_keeps_its_day},
            {"two_approved_before_it_keep_their_days", t_two_approved_before_it_keep_their_days},
            {"an_approval_of_an_earlier_step_holds_no_day", t_an_approval_of_an_earlier_step_holds_no_day})
