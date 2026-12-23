#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/week_batch/tests/week_batch_bench.h"
#include "systems/posting/editorial/week_batch/week_batch.h"

static posts_state week_batch_handler_posts_state;
static rules_state week_batch_handler_rules_state;
static week_batch_state week_batch_handler_batch_state;
static posting_content_state week_batch_handler_content_state;
static publications_book week_batch_handler_pubs_state;
static schedule_state week_batch_handler_schedule_state;
static unsigned char week_batch_handler_place[64];
static uint16_t week_batch_handler_kind;
static uint16_t week_batch_handler_refuse_kind;
static uint32_t week_batch_handler_reserves;
static uint32_t week_batch_handler_commits;
static uint32_t week_batch_handler_released;
static uint32_t week_batch_handler_scheduled;

static void week_batch_handler_zone(ctest_t *test) {
    editorial_rule_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    CHECK(test, week_batch_bench_open());
    CHECK_EQ_I64(test, week_batch_bench_zone(&zone), EVTEST_OK);
}

static void week_batch_handler_cadence(ctest_t *test) {
    editorial_rule_cadence_set cadence = {.lead_s = 3600u, .max_per_day = 4u, .channel = 1u, .pref_hour = 9u};
    CHECK_EQ_I64(test, week_batch_bench_cadence(&cadence), EVTEST_OK);
}

static void week_batch_handler_configure(ctest_t *test) {
    week_batch_handler_zone(test);
    week_batch_handler_cadence(test);
}

static int64_t week_batch_handler_approval_s(void) {
    return (int64_t)20619 * 86400;
}

static int64_t week_batch_handler_approval_us(void) {
    return week_batch_handler_approval_s() * 1000000;
}

static unsigned char *week_batch_handler_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    (void)out;
    week_batch_handler_reserves += 1u;
    if (kind == week_batch_handler_refuse_kind) return NULL;
    if (length > sizeof week_batch_handler_place) return NULL;
    week_batch_handler_kind = kind;
    return week_batch_handler_place;
}

static void week_batch_handler_commit(ev_out *out) {
    (void)out;
    week_batch_handler_commits += 1u;
    if (week_batch_handler_kind == EDITORIAL_WEEK_BATCH_RELEASED) week_batch_handler_released += 1u;
    if (week_batch_handler_kind == EDITORIAL_POST_SCHEDULED) week_batch_handler_scheduled += 1u;
}

static rules_state week_batch_handler_plan_room;

static void *week_batch_handler_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof week_batch_handler_plan_room;
    return &week_batch_handler_plan_room;
}

static ev_handle_fn week_batch_handler_for(uint16_t kind) {
    for (uint16_t index = 0u; index < week_batch_module.handler_count; index++) {
        if (week_batch_module.handlers[index].kind == kind) return week_batch_module.handlers[index].handle;
    }
    return NULL;
}

static void week_batch_handler_open_counted(ev_view_read reads[6]) {
    memset(&week_batch_handler_pubs_state, 0, sizeof week_batch_handler_pubs_state);
    schedule_init(&week_batch_handler_schedule_state);
    reads[4] = (ev_view_read){.state = &week_batch_handler_pubs_state, .bytes = sizeof week_batch_handler_pubs_state};
    reads[5] = (ev_view_read){.state = &week_batch_handler_schedule_state,
                              .bytes = sizeof week_batch_handler_schedule_state};
}

static void week_batch_handler_open_fixture(ev_view_read reads[6], ev_view *view) {
    posts_init(&week_batch_handler_posts_state);
    rules_state_init(&week_batch_handler_rules_state);
    week_batch_init(&week_batch_handler_batch_state);
    memset(&week_batch_handler_content_state, 0, sizeof week_batch_handler_content_state);
    reads[0] = (ev_view_read){.state = &week_batch_handler_posts_state,
                              .bytes = sizeof week_batch_handler_posts_state};
    reads[1] = (ev_view_read){.state = &week_batch_handler_rules_state,
                              .bytes = sizeof week_batch_handler_rules_state};
    reads[2] = (ev_view_read){.state = &week_batch_handler_batch_state,
                              .bytes = sizeof week_batch_handler_batch_state};
    reads[3] = (ev_view_read){.state = &week_batch_handler_content_state,
                              .bytes = sizeof week_batch_handler_content_state};
    week_batch_handler_open_counted(reads);
    *view = (ev_view){.reads = reads, .read_count = 6};
    week_batch_handler_reserves = 0u;
    week_batch_handler_commits = 0u;
    week_batch_handler_released = 0u;
    week_batch_handler_scheduled = 0u;
}

static void week_batch_handler_rule(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_cadence_set rhythm = {.max_per_day = 4u, .channel = 1u, .pref_hour = 9u};
    CHECK_EQ_U64(test, rules_apply_zone(&week_batch_handler_rules_state, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&week_batch_handler_rules_state, &rhythm), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_week_batch(&week_batch_handler_rules_state, 1u, 1u), RULES_OK);
}

static const posts_entry *week_batch_handler_approved_post(void) {
    posts_entry *entry = &week_batch_handler_posts_state.entries[0];
    memset(entry, 0, sizeof *entry);
    week_batch_bench_post_id(entry->post_id, 1u);
    entry->channel = 1u;
    entry->state = EDITORIAL_POST_APPROVED_STATE;
    entry->event_start_utc = (int64_t)20619 * 86400;
    entry->revision = 1u;
    entry->updated_us = 1000000;
    week_batch_handler_posts_state.count = 1u;
    return entry;
}

static void week_batch_handler_post_event(ctest_t *test, uint16_t kind) {
    ev_view_read reads[6];
    ev_view view;
    ev_out out = {.reserve = week_batch_handler_reserve, .commit = week_batch_handler_commit,
                  .scratch = week_batch_handler_scratch, .host = NULL};
    ev_handle_fn handle = week_batch_handler_for(kind);
    editorial_post_approved event;
    ev_head head;
    const posts_entry *entry;
    week_batch_handler_open_fixture(reads, &view);
    week_batch_handler_rule(test);
    entry = week_batch_handler_approved_post();
    memset(&event, 0, sizeof event);
    memcpy(event.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    event.revision = entry->revision;
    event.person = 7u;
    head = (ev_head){.len = sizeof event, .kind = kind, .time_us = 1000000};
    CHECK(test, handle != NULL);
    if (handle != NULL) handle(&view, &head, (const unsigned char *)&event, &out);
}

static void t_week_batch_handler_refusal_rule_set_disabled(ctest_t *test) {
    week_batch_handler_configure(test);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 0u, week_batch_handler_approval_us()), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_WEEK_BATCH_RELEASED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_CLOCK_WAKE), 0);
}

static void t_week_batch_handler_refusal_rule_set_without_approved(ctest_t *test) {
    week_batch_handler_configure(test);
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, (int64_t)20621 * 86400, "Draft event"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, week_batch_handler_approval_us()), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_WEEK_BATCH_RELEASED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_CLOCK_WAKE), 0);
}

static void t_week_batch_handler_refusal_tick_with_rule_off(ctest_t *test) {
    week_batch_handler_configure(test);
    CHECK_EQ_I64(test, week_batch_bench_tick(week_batch_handler_approval_us(), 0u), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_WEEK_BATCH_RELEASED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_CLOCK_WAKE), 0);
}

static void t_week_batch_handler_refusal_tick_without_approved(ctest_t *test) {
    week_batch_handler_configure(test);
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, (int64_t)20621 * 86400, "Draft event"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, week_batch_handler_approval_us()), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_tick(week_batch_handler_approval_us(), 0u), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_WEEK_BATCH_RELEASED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_CLOCK_WAKE), 0);
}

static void t_week_batch_handler_refusal_withdrawn_draft_without_approved(ctest_t *test) {
    week_batch_handler_configure(test);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, week_batch_handler_approval_us()), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, (int64_t)20621 * 86400, "Draft event"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_withdraw(1u, week_batch_handler_approval_us()), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_WEEK_BATCH_RELEASED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_CLOCK_WAKE), 0);
}

static void t_week_batch_handler_refusal_post_week_day_invalid(ctest_t *test) {
    week_batch_handler_configure(test);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, week_batch_handler_approval_us()), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, -86400, "Before epoch"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_approve(1u, week_batch_handler_approval_us()), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_WEEK_BATCH_RELEASED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_CLOCK_WAKE), 0);
}

static void t_week_batch_handler_refusal_rule_set_channel_invalid(ctest_t *test) {
    ev_view_read reads[6];
    ev_view view;
    ev_out out = {.reserve = week_batch_handler_reserve, .commit = week_batch_handler_commit,
                  .scratch = week_batch_handler_scratch, .host = NULL};
    ev_handle_fn handle;
    editorial_rule_week_batch event;
    ev_head head;
    week_batch_handler_open_fixture(reads, &view);
    memset(&event, 0, sizeof event);
    event.channel = 0u;
    event.enabled = 1u;
    head = (ev_head){.len = sizeof event, .kind = EDITORIAL_RULE_WEEK_BATCH_SET, .time_us = 1000000};
    handle = week_batch_handler_for(EDITORIAL_RULE_WEEK_BATCH_SET);
    CHECK(test, handle != NULL);
    if (handle != NULL) handle(&view, &head, (const unsigned char *)&event, &out);
    CHECK_EQ_U64(test, week_batch_handler_reserves, 0);
    CHECK_EQ_U64(test, week_batch_count(&week_batch_handler_batch_state), 0);
}

static void t_week_batch_handler_refusal_schedule_missing_cadence(ctest_t *test) {
    int64_t approval_us = week_batch_handler_approval_us();
    week_batch_handler_zone(test);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, approval_us), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, (int64_t)20621 * 86400, "Release event"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_approve(1u, approval_us), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_WEEK_BATCH_RELEASED), 1);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
}

static void t_week_batch_handler_refusal_schedule_too_late(ctest_t *test) {
    int64_t approval_s = week_batch_handler_approval_s();
    int64_t approval_us = week_batch_handler_approval_us();
    week_batch_handler_configure(test);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, approval_us), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, approval_s - 2 * 86400, "Late event"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_approve(1u, approval_us), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_WEEK_BATCH_RELEASED), 1);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
}

static void t_week_batch_handler_refusal_unknown_post(ctest_t *test) {
    ev_view_read reads[6];
    ev_view view;
    ev_out out = {.reserve = week_batch_handler_reserve, .commit = week_batch_handler_commit,
                  .scratch = week_batch_handler_scratch, .host = NULL};
    ev_handle_fn handle;
    editorial_post_approved event;
    ev_head head;
    week_batch_handler_open_fixture(reads, &view);
    memset(&event, 0, sizeof event);
    week_batch_bench_post_id(event.post_id, 5u);
    event.revision = 1u;
    event.person = 7u;
    head = (ev_head){.len = sizeof event, .kind = EDITORIAL_POST_APPROVED, .time_us = 1000000};
    handle = week_batch_handler_for(EDITORIAL_POST_APPROVED);
    CHECK(test, handle != NULL);
    if (handle != NULL) handle(&view, &head, (const unsigned char *)&event, &out);
    CHECK_EQ_U64(test, week_batch_handler_reserves, 0);
    CHECK_EQ_U64(test, week_batch_count(&week_batch_handler_batch_state), 0);
}

static void t_week_batch_handler_refusal_missing_view_state(ctest_t *test) {
    ev_view view;
    ev_out out = {.reserve = week_batch_handler_reserve, .commit = week_batch_handler_commit,
                  .scratch = week_batch_handler_scratch, .host = NULL};
    ev_handle_fn handle;
    editorial_post_approved event;
    ev_head head;
    memset(&view, 0, sizeof view);
    memset(&event, 0, sizeof event);
    week_batch_bench_post_id(event.post_id, 5u);
    head = (ev_head){.len = sizeof event, .kind = EDITORIAL_POST_APPROVED, .time_us = 1000000};
    handle = week_batch_handler_for(EDITORIAL_POST_APPROVED);
    week_batch_handler_reserves = 0u;
    CHECK(test, handle != NULL);
    if (handle != NULL) handle(&view, &head, (const unsigned char *)&event, &out);
    CHECK_EQ_U64(test, week_batch_handler_reserves, 0);
}

static void t_week_batch_handler_refusal_release_reserve(ctest_t *test) {
    week_batch_handler_refuse_kind = EDITORIAL_WEEK_BATCH_RELEASED;
    week_batch_handler_post_event(test, EDITORIAL_POST_APPROVED);
    CHECK_EQ_U64(test, week_batch_handler_reserves, 1);
    CHECK_EQ_U64(test, week_batch_handler_commits, 0);
    CHECK_EQ_U64(test, week_batch_handler_released, 0);
    CHECK_EQ_U64(test, week_batch_handler_scheduled, 0);
    CHECK_EQ_U64(test, week_batch_count(&week_batch_handler_batch_state), 0);
}

static void t_week_batch_handler_refusal_scheduled_reserve(ctest_t *test) {
    week_batch_handler_refuse_kind = EDITORIAL_POST_SCHEDULED;
    week_batch_handler_post_event(test, EDITORIAL_POST_APPROVED);
    CHECK(test, week_batch_handler_reserves >= 2u);
    CHECK_EQ_U64(test, week_batch_handler_released, 1);
    CHECK_EQ_U64(test, week_batch_handler_scheduled, 0);
    CHECK_EQ_U64(test, week_batch_count(&week_batch_handler_batch_state), 0);
}

CTEST_SUITE("week_batch_handler_refusal",
            {"rule_set_disabled", t_week_batch_handler_refusal_rule_set_disabled},
            {"rule_set_without_approved", t_week_batch_handler_refusal_rule_set_without_approved},
            {"tick_with_rule_off", t_week_batch_handler_refusal_tick_with_rule_off},
            {"tick_without_approved", t_week_batch_handler_refusal_tick_without_approved},
            {"withdrawn_draft_without_approved", t_week_batch_handler_refusal_withdrawn_draft_without_approved},
            {"post_week_day_invalid", t_week_batch_handler_refusal_post_week_day_invalid},
            {"rule_set_channel_invalid", t_week_batch_handler_refusal_rule_set_channel_invalid},
            {"schedule_missing_cadence", t_week_batch_handler_refusal_schedule_missing_cadence},
            {"schedule_too_late", t_week_batch_handler_refusal_schedule_too_late},
            {"unknown_post", t_week_batch_handler_refusal_unknown_post},
            {"missing_view_state", t_week_batch_handler_refusal_missing_view_state},
            {"release_reserve", t_week_batch_handler_refusal_release_reserve},
            {"scheduled_reserve", t_week_batch_handler_refusal_scheduled_reserve})
