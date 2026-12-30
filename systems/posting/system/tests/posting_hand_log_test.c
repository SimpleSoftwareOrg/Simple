#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    LOG_BOT = 1,
    LOG_CAN_BOTH = 3,
    LOG_CALLED = 42,
    LOG_WAITING = 43,
    LOG_TURNS = 6,
    LOG_TURN_S = 200,
    LOG_NOW = POSTING_BENCH_START_UTC + 50,
    LOG_NEXT = POSTING_BENCH_START_UTC + 1050,
    LOG_LATER = POSTING_BENCH_START_UTC + 3000
};

static const char LOG_SENT[] = "{\"ok\":true,\"result\":{\"message_id\":42}}";

static void log_desc(ctest_t *test) {
    const e2e_chan_spec spec = {.channel = LOG_BOT, .mode = EDITORIAL_MODE_API, .outcome_class = EDITORIAL_CLASS_RECORD_ONLY, .service = 1,
                                .flags = LOG_CAN_BOTH, .image_max = 4, .name = "chan"};
    CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &spec), EVSTEP_DONE);
}

static void log_plan(ctest_t *test, uint32_t num, const char *text, int64_t due_utc) {
    const e2e_post_spec post = {.num = num, .channel = LOG_BOT, .mode = 1, .text = text, .due_utc = due_utc};
    CHECK_EQ_I64(test, e2e_schedule_to_due(approval_kit_bench(), &post), EVSTEP_DONE);
}

static uint32_t log_say_by_hand(void) {
    evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0;
    uint32_t changed = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        const size_t mode_at = (size_t)(rec.payload - area->bytes) + offsetof(editorial_channel_set, mode);
        if (rec.head.kind == EDITORIAL_CHANNEL_SET) {
            area->bytes[mode_at] = EDITORIAL_MODE_MANUAL;
            if (rawfile_seal(area->bytes + offset, area->used - offset)) changed += 1u;
        }
        offset += rec.size;
    }
    return changed;
}

static void log_of_the_older_binary(ctest_t *test) {
    approval_kit_open(test, LOG_BOT, LOG_CAN_BOTH);
    approval_kit_mode(test, EDITORIAL_MODE_API);
    log_desc(test);
    approval_kit_schedule(test, LOG_BOT, LOG_NOW);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, LOG_SENT);
    log_plan(test, LOG_CALLED, "The second dances", LOG_NEXT);
    log_plan(test, LOG_WAITING, "The third dances", LOG_LATER);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK_EQ_U64(test, log_say_by_hand(), 1);
    approval_kit_restart(test);
}

static void log_runs(ctest_t *test, uint32_t calls) {
    for (uint32_t turn = 0; turn < LOG_TURNS; turn++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, LOG_TURN_S), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1u), EVSTEP_DONE);
    }
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void t_hand_log_of_two_modes_sends_nothing_more(ctest_t *test) {
    log_of_the_older_binary(test);
    approval_kit_answer(test, LOG_SENT);
    log_runs(test, 2);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("state: live"));
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "The third"));
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alert kind=manual_pack"));
    CHECK(test, approval_kit_says("the channel gave no clear answer; the post may be online") && approval_kit_says("action=resolve pub_id="));
    CHECK(test, approval_kit_says("because its setting alone still says so") && !approval_kit_says("post it there by hand"));
}

static void t_hand_log_of_two_modes_sends_nothing_old_after_the_way_back(ctest_t *test) {
    log_of_the_older_binary(test);
    approval_kit_answer(test, LOG_SENT);
    log_runs(test, 2);
    approval_kit_mode(test, EDITORIAL_MODE_API);
    log_runs(test, 2);
    approval_kit_restart(test);
    log_runs(test, 2);
}

CTEST_SUITE("posting_hand_log",
            {"of_two_modes_sends_nothing_more", t_hand_log_of_two_modes_sends_nothing_more},
            {"of_two_modes_sends_nothing_old_after_the_way_back", t_hand_log_of_two_modes_sends_nothing_old_after_the_way_back})
