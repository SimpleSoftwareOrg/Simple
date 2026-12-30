#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { QUICKWEEK_SOON = POSTING_BENCH_START_UTC + 50, QUICKWEEK_STEP_S = 60, QUICKWEEK_MORE_BYTES = 200,
       QUICKWEEK_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

static const char QUICKWEEK_ONLINE[] = "{\"ok\":true,\"result\":{\"message_id\":77,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static uint32_t quickweek_started(uint16_t operation) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0;
    uint32_t count = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        channels_started started;
        if (rec.head.kind == CHANNELS_STARTED && rec.head.len == sizeof started) {
            memcpy(&started, rec.payload, sizeof started);
            if (started.operation == operation) count += 1u;
        }
        offset += rec.size;
    }
    return count;
}

static void quickweek_go(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, QUICKWEEK_STEP_S), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1u), EVSTEP_DONE);
}

static void quickweek_wait(ctest_t *test) {
    for (uint32_t round = 0; round < 3u; round++) quickweek_go(test);
}

static void quickweek_goes_live(ctest_t *test) {
    approval_kit_open(test, 1u, QUICKWEEK_CAN_BOTH);
    approval_kit_schedule(test, 1u, QUICKWEEK_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, QUICKWEEK_ONLINE);
    quickweek_wait(test);
    CHECK_EQ_U64(test, quickweek_started(CHANNELS_OP_SEND), 1u);
}

static void quickweek_correct(ctest_t *test, const char *text) {
    char more[QUICKWEEK_MORE_BYTES];
    (void)snprintf(more, sizeof more, ",\"text\":\"%s\"", text);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, more));
    CHECK(test, approval_kit_approve(test));
}

static void quickweek_blocked_week(ctest_t *test) {
    static const editorial_rule_week_batch rule = {.channel = 1u, .enabled = 1u};
    struct quickweek_draft {
        editorial_draft_wanted event;
        char text[8];
    } draft = {.event = {.event_start_utc = APPROVAL_KIT_START, .revision = 1u, .editor = 9u, .text_bytes = sizeof draft.text, .channel = 1u, .brand = 1u,
                         .lang = {'e', 'n'}, .origin = EDITORIAL_ORIGIN_PERSON, .actor = EDITORIAL_ORIGIN_PERSON}, .text = "Blocking"};
    posting_bench_id(draft.event.post_id, 0x10u, 7u);
    posting_bench_id(draft.event.event_id, 0x20u, 7u);
    posting_approval_mark_no_event(draft.event.event_id);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_DRAFT_WANTED, &draft, (uint32_t)(sizeof draft.event + sizeof draft.text)),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule), EVSTEP_DONE);
}

static void t_quickweek_a_correction_does_not_wait_for_the_week(ctest_t *test) {
    quickweek_goes_live(test);
    quickweek_blocked_week(test);
    quickweek_correct(test, "Second");
    CHECK(test, approval_kit_says("it changes the post that is live"));
    CHECK(test, !approval_kit_says("held for the week's batch"));
    quickweek_wait(test);
    CHECK_EQ_U64(test, quickweek_started(CHANNELS_OP_EDIT), 1u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && !approval_kit_says("state=held"));
}

static void quickweek_rhythm(ctest_t *test) {
    static const editorial_rule_cadence_set rhythm = {.lead_s = 60u, .max_per_day = 4u, .channel = 1u, .pref_hour = 11u};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm), EVSTEP_DONE);
}

static void quickweek_names_no_time(ctest_t *test) {
    quickweek_rhythm(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second\""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("proposed: "));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("Winter Show") && !approval_kit_says("proposed="));
    CHECK(test, approval_kit_approve(test) && approval_kit_says("; it changes the post that is live\n"));
    CHECK(test, !approval_kit_says("planned for"));
    quickweek_wait(test);
    CHECK_EQ_U64(test, quickweek_started(CHANNELS_OP_EDIT), 1u);
}

static void t_quickweek_a_correction_names_no_planned_time(ctest_t *test) {
    static const editorial_rule_week_batch rule = {.channel = 1u, .enabled = 1u};
    quickweek_goes_live(test);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule), EVSTEP_DONE);
    quickweek_names_no_time(test);
}

static void t_quickweek_nor_does_it_without_the_week_rule(ctest_t *test) {
    quickweek_goes_live(test);
    quickweek_names_no_time(test);
}

static void t_quickweek_another_post_still_names_its_time(ctest_t *test) {
    quickweek_goes_live(test);
    quickweek_blocked_week(test);
    quickweek_rhythm(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(" proposed=20"));
}

CTEST_SUITE("posting_quick_week",
            {"a_correction_names_no_planned_time", t_quickweek_a_correction_names_no_planned_time},
            {"nor_does_it_without_the_week_rule", t_quickweek_nor_does_it_without_the_week_rule},
            {"another_post_still_names_its_time", t_quickweek_another_post_still_names_its_time},
            {"a_correction_does_not_wait_for_the_week", t_quickweek_a_correction_does_not_wait_for_the_week})
