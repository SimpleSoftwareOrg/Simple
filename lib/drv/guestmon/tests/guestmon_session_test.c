#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/guestmon/tests/kit.h"

static const char guestmon_greeting[] = "{\"QMP\":{\"version\":{\"qemu\":{\"major\":8,\"minor\":2,\"micro\":0}}}}";
static const char guestmon_caps_ok[] = "{\"return\":{},\"id\":1}";
static const char guestmon_caps_cmd[] = "{\"execute\":\"qmp_capabilities\",\"id\":1}\n";

static const kit_seen_event *guestmon_find_event(uint16_t kind, uint32_t nth) {
    const kit_panel_state *state = guestmon_kit_state();
    uint32_t seen = 0u;
    for (uint32_t idx = 0u; idx < state->count; idx++) {
        if (state->events[idx].kind == kind) {
            if (seen == nth) {
                return &state->events[idx];
            }
            seen++;
        }
    }
    return NULL;
}

static uint32_t guestmon_count_event(uint16_t kind) {
    const kit_panel_state *state = guestmon_kit_state();
    uint32_t seen = 0u;
    for (uint32_t idx = 0u; idx < state->count; idx++) {
        if (state->events[idx].kind == kind) {
            seen++;
        }
    }
    return seen;
}

static void guestmon_bring_up(ctest_t *test, uint32_t timeout_ms) {
    const qmpsim_step steps[] = {
        {QMPSIM_STEP_LINE, core_str_from_cstr(guestmon_greeting)},
        {QMPSIM_STEP_LINE, core_str_from_cstr(guestmon_caps_ok)},
    };
    guestmon_kit_reset(steps, 2u, timeout_ms);
    CHECK(test, guestmon_kit_start());
    guestmon_kit_turn();
    guestmon_kit_turn();
    CHECK_EQ_I64(test, guestmon_session_state(&guestmon_kit.monitor), GUESTMON_ST_READY);
}

static void t_guestmon_handshake_sends_caps_and_emits_up(ctest_t *test) {
    const qmpsim_step steps[] = {
        {QMPSIM_STEP_LINE, core_str_from_cstr(guestmon_greeting)},
        {QMPSIM_STEP_LINE, core_str_from_cstr(guestmon_caps_ok)},
    };
    guestmon_kit_reset(steps, 2u, 0u);
    CHECK(test, guestmon_kit_start());
    CHECK_EQ_I64(test, guestmon_session_state(&guestmon_kit.monitor), GUESTMON_ST_DOWN);
    guestmon_kit_turn();
    CHECK_EQ_I64(test, guestmon_session_state(&guestmon_kit.monitor), GUESTMON_ST_GREETING);
    guestmon_kit_turn();
    CHECK_EQ_I64(test, guestmon_session_state(&guestmon_kit.monitor), GUESTMON_ST_READY);
    core_str_t rec = guestmon_kit_recorded();
    CHECK_EQ_MEM(test, rec.ptr, rec.len, guestmon_caps_cmd, strlen(guestmon_caps_cmd));
    CHECK_EQ_U64(test, guestmon_count_event(KIT_IN_UP), 1u);
    CHECK_EQ_U64(test, guestmon_count_event(KIT_IN_DOWN), 0u);
    CHECK_EQ_U64(test, guestmon_kit.monitor.timeout_ms, 5000u);
}

static void t_guestmon_request_while_down_fails_without_queueing(ctest_t *test) {
    guestmon_kit_reset(NULL, 0u, 0u);
    guestmon_kit.peer.config.connect_result = QMP_IO_NET;
    CHECK(test, guestmon_kit_start());
    CHECK(test, guestmon_kit_push_move(11u, 100u, 200u));
    guestmon_kit_turn();
    const kit_seen_event *fail = guestmon_find_event(KIT_IN_FAILED, 0u);
    guestmon_failed record;
    CHECK(test, fail != NULL);
    if (fail == NULL) {
        return;
    }
    memcpy(&record, fail->payload, sizeof record);
    CHECK_EQ_U64(test, record.request_num, 11u);
    CHECK_EQ_U64(test, record.cmd_id, 0u);
    CHECK_EQ_U64(test, record.reason, 1u);
    CHECK_EQ_U64(test, guestmon_count_event(KIT_IN_DOWN), 1u);
    CHECK_EQ_U64(test, guestmon_kit_recorded().len, 0u);
}

static void t_guestmon_request_while_busy_fails_immediately(ctest_t *test) {
    guestmon_bring_up(test, 0u);
    CHECK(test, guestmon_kit_push_move(1u, 10u, 20u));
    CHECK(test, guestmon_kit_push_move(2u, 30u, 40u));
    guestmon_kit_turn();
    const kit_seen_event *fail = guestmon_find_event(KIT_IN_FAILED, 0u);
    guestmon_failed record;
    CHECK(test, fail != NULL);
    if (fail == NULL) {
        return;
    }
    memcpy(&record, fail->payload, sizeof record);
    CHECK_EQ_U64(test, record.request_num, 2u);
    CHECK_EQ_U64(test, record.reason, 2u);
    CHECK(test, guestmon_in_flight(&guestmon_kit.monitor));
}

static void t_guestmon_error_return_fails_with_monitor_err(ctest_t *test) {
    const qmpsim_step reply[] = {
        {QMPSIM_STEP_LINE, core_str_from_cstr("{\"error\":{\"class\":\"GenericError\",\"desc\":\"no\"},\"id\":2}")},
    };
    guestmon_bring_up(test, 0u);
    CHECK(test, guestmon_kit_push_move(5u, 1u, 2u));
    CHECK(test, guestmon_kit_run());
    guestmon_kit_set_steps(reply, 1u);
    guestmon_kit_turn();
    const kit_seen_event *fail = guestmon_find_event(KIT_IN_FAILED, 0u);
    guestmon_failed record;
    CHECK(test, fail != NULL);
    if (fail == NULL) {
        return;
    }
    memcpy(&record, fail->payload, sizeof record);
    CHECK_EQ_U64(test, record.request_num, 5u);
    CHECK_EQ_U64(test, record.cmd_id, 2u);
    CHECK_EQ_U64(test, record.reason, 5u);
    CHECK(test, !guestmon_in_flight(&guestmon_kit.monitor));
}

static void t_guestmon_timeout_and_late_return_ignored_and_counted(ctest_t *test) {
    const qmpsim_step late[] = {{QMPSIM_STEP_LINE, core_str_from_cstr("{\"return\":{},\"id\":2}")}};
    guestmon_bring_up(test, 1000u);
    CHECK(test, guestmon_kit_push_move(9u, 50u, 60u));
    CHECK(test, guestmon_kit_run());
    guestmon_kit_turn();
    CHECK(test, guestmon_in_flight(&guestmon_kit.monitor));
    guestmon_kit_advance(1000u);
    guestmon_kit_set_steps(late, 1u);
    guestmon_kit_turn();
    const kit_seen_event *fail = guestmon_find_event(KIT_IN_FAILED, 0u);
    guestmon_failed record;
    CHECK(test, fail != NULL);
    if (fail != NULL) {
        memcpy(&record, fail->payload, sizeof record);
        CHECK_EQ_U64(test, record.request_num, 9u);
        CHECK_EQ_U64(test, record.reason, 3u);
    }
    CHECK_EQ_U64(test, guestmon_get_counts(&guestmon_kit.monitor).timeouts, 1u);
    CHECK_EQ_U64(test, guestmon_get_counts(&guestmon_kit.monitor).late_replies, 1u);
    CHECK_EQ_U64(test, guestmon_count_event(KIT_IN_DONE), 0u);
    CHECK_EQ_I64(test, guestmon_session_state(&guestmon_kit.monitor), GUESTMON_ST_READY);
}

static void guestmon_expect_failed(ctest_t *test, uint64_t req_num, uint8_t reason) {
    const kit_seen_event *fail = guestmon_find_event(KIT_IN_FAILED, 0u);
    guestmon_failed record;
    CHECK(test, fail != NULL);
    if (fail == NULL)
        return;
    memcpy(&record, fail->payload, sizeof record);
    CHECK_EQ_U64(test, record.request_num, req_num);
    CHECK_EQ_U64(test, record.reason, reason);
}

static void t_guestmon_close_mid_request_never_repeats_after_reconnect(ctest_t *test) {
    const qmpsim_step drop_then_up[] = {
        {QMPSIM_STEP_CLOSE, {NULL, 0u}},
        {QMPSIM_STEP_LINE, core_str_from_cstr(guestmon_greeting)},
        {QMPSIM_STEP_LINE, core_str_from_cstr("{\"return\":{},\"id\":3}")},
    };
    const char want_caps[] = "{\"execute\":\"qmp_capabilities\",\"id\":3}\n";
    guestmon_bring_up(test, 0u);
    CHECK(test, guestmon_kit_push_move(77u, 12u, 34u));
    CHECK(test, guestmon_kit_run());
    guestmon_kit_set_steps(drop_then_up, 3u);
    guestmon_kit_turn();
    CHECK_EQ_I64(test, guestmon_session_state(&guestmon_kit.monitor), GUESTMON_ST_DOWN);
    CHECK_EQ_U64(test, guestmon_count_event(KIT_IN_DOWN), 1u);
    guestmon_expect_failed(test, 77u, 6u);
    guestmon_kit_clear_recorded();
    guestmon_kit_advance(250u);
    guestmon_kit_turn();
    guestmon_kit_turn();
    CHECK_EQ_I64(test, guestmon_session_state(&guestmon_kit.monitor), GUESTMON_ST_READY);
    core_str_t rec = guestmon_kit_recorded();
    CHECK_EQ_MEM(test, rec.ptr, rec.len, want_caps, strlen(want_caps));
    CHECK_EQ_U64(test, guestmon_count_event(KIT_IN_UP), 2u);
}

static void guestmon_expect_vm_kind(ctest_t *test, uint32_t nth, uint8_t want_kind) {
    const kit_seen_event *seen = guestmon_find_event(KIT_IN_VM_EVENT, nth);
    guestmon_vm_event record;
    CHECK(test, seen != NULL);
    if (seen == NULL) {
        return;
    }
    memcpy(&record, seen->payload, sizeof record);
    CHECK_EQ_U64(test, record.kind, want_kind);
}

static void t_guestmon_vm_events_emit_closed_kinds_and_count_others(ctest_t *test) {
    const qmpsim_step events[] = {
        {QMPSIM_STEP_LINE, core_str_from_cstr("{\"event\":\"RTC_CHANGE\"}")},
        {QMPSIM_STEP_LINE, core_str_from_cstr("{\"event\":\"STOP\"}")},
        {QMPSIM_STEP_LINE, core_str_from_cstr("{\"event\":\"SHUTDOWN\"}")},
        {QMPSIM_STEP_LINE, core_str_from_cstr("{\"event\":\"RESET\"}")},
    };
    guestmon_bring_up(test, 0u);
    guestmon_kit_set_steps(events, 4u);
    guestmon_kit_turn();
    guestmon_counts counts = guestmon_get_counts(&guestmon_kit.monitor);
    CHECK_EQ_U64(test, counts.other_events, 1u);
    CHECK_EQ_U64(test, counts.vm_stop, 1u);
    CHECK_EQ_U64(test, counts.vm_shutdown, 1u);
    CHECK_EQ_U64(test, counts.vm_reset, 1u);
    CHECK_EQ_U64(test, guestmon_count_event(KIT_IN_VM_EVENT), 3u);
    guestmon_expect_vm_kind(test, 0u, 1u);
    guestmon_expect_vm_kind(test, 1u, 2u);
    guestmon_expect_vm_kind(test, 2u, 3u);
}

static void t_guestmon_backoff_schedule_pinned_and_resets_on_up(ctest_t *test) {
    const uint32_t want[10] = {250u, 500u, 1000u, 2000u, 4000u, 8000u, 16000u, 30000u, 30000u, 30000u};
    guestmon_kit_reset(NULL, 0u, 0u);
    guestmon_kit.peer.config.connect_result = QMP_IO_NET;
    CHECK(test, guestmon_kit_start());
    for (uint32_t step = 0u; step < 10u; step++) {
        uint32_t before = guestmon_kit.peer.connect_calls;
        guestmon_kit_turn();
        CHECK_EQ_U64(test, guestmon_kit.peer.connect_calls, before + 1u);
        CHECK_EQ_U64(test, guestmon_driver(&guestmon_kit.monitor).ops->idle_ms(&guestmon_kit.monitor), want[step]);
        guestmon_kit_advance(want[step] - 1u);
        guestmon_kit_turn();
        CHECK_EQ_U64(test, guestmon_kit.peer.connect_calls, before + 1u);
        guestmon_kit_advance(1u);
    }
    CHECK_EQ_U64(test, guestmon_count_event(KIT_IN_DOWN), 1u);
    const qmpsim_step up_steps[] = {
        {QMPSIM_STEP_LINE, core_str_from_cstr(guestmon_greeting)},
        {QMPSIM_STEP_LINE, core_str_from_cstr(guestmon_caps_ok)},
    };
    guestmon_kit.peer.config.connect_result = QMP_IO_OK;
    guestmon_kit_set_steps(up_steps, 2u);
    guestmon_kit_turn();
    guestmon_kit_turn();
    CHECK_EQ_I64(test, guestmon_session_state(&guestmon_kit.monitor), GUESTMON_ST_READY);
    CHECK_EQ_U64(test, guestmon_kit.monitor.backoff_step, 0u);
}

static void t_guestmon_oversized_line_drops_and_reconnects(ctest_t *test) {
    static char huge[GUESTMON_LINE_CAP + 32u];
    memset(huge, 'a', sizeof huge - 1u);
    huge[sizeof huge - 1u] = '\0';
    const qmpsim_step steps[] = {
        {QMPSIM_STEP_LINE, core_str_from_cstr(huge)},
        {QMPSIM_STEP_LINE, core_str_from_cstr(guestmon_greeting)},
        {QMPSIM_STEP_LINE, core_str_from_cstr("{\"return\":{},\"id\":2}")},
    };
    guestmon_bring_up(test, 0u);
    guestmon_kit_set_steps(steps, 3u);
    guestmon_kit_turn();
    CHECK_EQ_I64(test, guestmon_session_state(&guestmon_kit.monitor), GUESTMON_ST_DOWN);
    const kit_seen_event *down = guestmon_find_event(KIT_IN_DOWN, 0u);
    guestmon_down record;
    CHECK(test, down != NULL);
    if (down != NULL) {
        memcpy(&record, down->payload, sizeof record);
        CHECK_EQ_U64(test, record.reason, 4u);
    }
    guestmon_kit_advance(250u);
    guestmon_kit_turn();
    guestmon_kit_turn();
    CHECK_EQ_I64(test, guestmon_session_state(&guestmon_kit.monitor), GUESTMON_ST_READY);
    CHECK_EQ_U64(test, guestmon_count_event(KIT_IN_UP), 2u);
}

CTEST_SUITE("guestmon_session",
            {"guestmon_handshake_sends_caps_and_emits_up", t_guestmon_handshake_sends_caps_and_emits_up},
            {"guestmon_request_while_down_fails_without_queueing",
             t_guestmon_request_while_down_fails_without_queueing},
            {"guestmon_request_while_busy_fails_immediately", t_guestmon_request_while_busy_fails_immediately},
            {"guestmon_error_return_fails_with_monitor_err", t_guestmon_error_return_fails_with_monitor_err},
            {"guestmon_timeout_and_late_return_ignored_and_counted",
             t_guestmon_timeout_and_late_return_ignored_and_counted},
            {"guestmon_close_mid_request_never_repeats_after_reconnect",
             t_guestmon_close_mid_request_never_repeats_after_reconnect},
            {"guestmon_vm_events_emit_closed_kinds_and_count_others",
             t_guestmon_vm_events_emit_closed_kinds_and_count_others},
            {"guestmon_backoff_schedule_pinned_and_resets_on_up",
             t_guestmon_backoff_schedule_pinned_and_resets_on_up},
            {"guestmon_oversized_line_drops_and_reconnects", t_guestmon_oversized_line_drops_and_reconnects})
