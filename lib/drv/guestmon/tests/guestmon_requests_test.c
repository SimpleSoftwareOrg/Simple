#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/guestmon/tests/kit.h"

static const char req_greeting[] = "{\"QMP\":{\"version\":{\"qemu\":{\"major\":8,\"minor\":2,\"micro\":0}}}}";
static const char req_caps_ok[] = "{\"return\":{},\"id\":1}";

static const char *const pinned_qcodes[65] = {
    "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m",
    "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z",
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
    "minus", "equal", "bracket_left", "bracket_right", "backslash", "semicolon",
    "apostrophe", "grave_accent", "comma", "dot", "slash", "spc",
    "ret", "tab", "esc", "backspace", "delete",
    "up", "down", "left", "right", "home", "end", "pgup", "pgdn",
    "shift", "ctrl", "alt", "alt_r",
};

static void req_bring_up(ctest_t *test) {
    const qmpsim_step steps[] = {
        {QMPSIM_STEP_LINE, core_str_from_cstr(req_greeting)},
        {QMPSIM_STEP_LINE, core_str_from_cstr(req_caps_ok)},
    };
    guestmon_kit_reset(steps, 2u, 0u);
    CHECK(test, guestmon_kit_start());
    guestmon_kit_turn();
    guestmon_kit_turn();
    CHECK_EQ_I64(test, guestmon_session_state(&guestmon_kit.monitor), GUESTMON_ST_READY);
    guestmon_kit_clear_recorded();
}

static void req_round_trip(ctest_t *test, const char *reply_line) {
    qmpsim_step step = {QMPSIM_STEP_LINE, core_str_from_cstr(reply_line)};
    CHECK(test, guestmon_kit_run());
    guestmon_kit_set_steps(&step, 1u);
    guestmon_kit_turn();
}

static void t_guestmon_move_exact_bytes_and_done(ctest_t *test) {
    const char want[] =
        "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
        "{\"type\":\"abs\",\"data\":{\"axis\":\"x\",\"value\":16384}},"
        "{\"type\":\"abs\",\"data\":{\"axis\":\"y\",\"value\":32767}}]},\"id\":2}\n";
    req_bring_up(test);
    CHECK(test, guestmon_kit_push_move(10u, 16384u, 32767u));
    req_round_trip(test, "{\"return\":{},\"id\":2}");
    core_str_t rec = guestmon_kit_recorded();
    CHECK_EQ_MEM(test, rec.ptr, rec.len, want, strlen(want));
    CHECK_EQ_U64(test, guestmon_kit_state()->events[1].kind, KIT_IN_DONE);
}

static void t_guestmon_button_left_middle_right_exact_bytes(ctest_t *test) {
    const char want[] =
        "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
        "{\"type\":\"btn\",\"data\":{\"button\":\"left\",\"down\":true}}]},\"id\":2}\n"
        "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
        "{\"type\":\"btn\",\"data\":{\"button\":\"middle\",\"down\":false}}]},\"id\":3}\n"
        "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
        "{\"type\":\"btn\",\"data\":{\"button\":\"right\",\"down\":true}}]},\"id\":4}\n";
    req_bring_up(test);
    CHECK(test, guestmon_kit_push_button(21u, 1u, 1u));
    req_round_trip(test, "{\"return\":{},\"id\":2}");
    CHECK(test, guestmon_kit_push_button(22u, 2u, 0u));
    req_round_trip(test, "{\"return\":{},\"id\":3}");
    CHECK(test, guestmon_kit_push_button(23u, 3u, 1u));
    req_round_trip(test, "{\"return\":{},\"id\":4}");
    core_str_t rec = guestmon_kit_recorded();
    CHECK_EQ_MEM(test, rec.ptr, rec.len, want, strlen(want));
}

static void t_guestmon_key_down_and_up_exact_bytes(ctest_t *test) {
    const char want[] =
        "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
        "{\"type\":\"key\",\"data\":{\"key\":{\"type\":\"qcode\",\"data\":\"ret\"},\"down\":true}}]},\"id\":2}\n"
        "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
        "{\"type\":\"key\",\"data\":{\"key\":{\"type\":\"qcode\",\"data\":\"pgdn\"},\"down\":false}}]},\"id\":3}\n";
    req_bring_up(test);
    CHECK(test, guestmon_kit_push_key(31u, GUESTMON_KEY_ENTER, 1u));
    req_round_trip(test, "{\"return\":{},\"id\":2}");
    CHECK(test, guestmon_kit_push_key(32u, GUESTMON_KEY_PAGE_DOWN, 0u));
    req_round_trip(test, "{\"return\":{},\"id\":3}");
    core_str_t rec = guestmon_kit_recorded();
    CHECK_EQ_MEM(test, rec.ptr, rec.len, want, strlen(want));
}

static void t_guestmon_closed_key_table_pinned(ctest_t *test) {
    CHECK(test, guestmon_key_qcode(0u) == NULL);
    for (uint16_t code = 1u; code <= 65u; code++) {
        CHECK_EQ_STR(test, guestmon_key_qcode(code), pinned_qcodes[code - 1u]);
    }
    CHECK(test, guestmon_key_qcode(66u) == NULL);
    CHECK(test, guestmon_key_qcode(UINT16_MAX) == NULL);
}

static void t_guestmon_bad_requests_refused_without_sending(ctest_t *test) {
    req_bring_up(test);
    guestmon_key bad_key = {.request_num = 1u, .key_code = 66u, .pressed = 1u, .reserved = {0}};
    guestmon_button bad_btn = {.request_num = 2u, .button = 4u, .pressed = 1u, .reserved = {0}};
    guestmon_pointer_move bad_pos = {.request_num = 3u, .pos_x = 32768u, .pos_y = 0u, .reserved = {0}};
    CHECK(test, guestmon_kit_deliver_raw(KIT_OUT_KEY, &bad_key, sizeof bad_key, false));
    CHECK(test, guestmon_kit_deliver_raw(KIT_OUT_BUTTON, &bad_btn, sizeof bad_btn, false));
    CHECK(test, guestmon_kit_deliver_raw(KIT_OUT_MOVE, &bad_pos, sizeof bad_pos, false));
    CHECK(test, guestmon_kit_deliver_raw(KIT_OUT_MOVE, &bad_pos, 4u, false));
    CHECK(test, guestmon_kit_run());
    CHECK_EQ_U64(test, guestmon_kit_recorded().len, 0u);
    CHECK(test, !guestmon_in_flight(&guestmon_kit.monitor));
    CHECK_EQ_U64(test, guestmon_kit_state()->total, 5u);
    for (uint32_t idx = 1u; idx < 5u; idx++) {
        guestmon_failed fail;
        memcpy(&fail, guestmon_kit_state()->events[idx].payload, sizeof fail);
        CHECK_EQ_U64(test, fail.reason, 4u);
    }
}

static void t_guestmon_init_refuses_bad_config(ctest_t *test) {
    guestmon_config cfg;
    CHECK(test, !guestmon_init(NULL, NULL));
    CHECK(test, !guestmon_init(&guestmon_kit.monitor, NULL));
    guestmon_kit_reset(NULL, 0u, 99u);
    CHECK(test, !guestmon_kit_start());
    guestmon_kit_reset(NULL, 0u, 60001u);
    CHECK(test, !guestmon_kit_start());
    memset(&cfg, 0, sizeof cfg);
    CHECK(test, !guestmon_init(&guestmon_kit.monitor, &cfg));
}

CTEST_SUITE("guestmon_requests",
            {"guestmon_move_exact_bytes_and_done", t_guestmon_move_exact_bytes_and_done},
            {"guestmon_button_left_middle_right_exact_bytes", t_guestmon_button_left_middle_right_exact_bytes},
            {"guestmon_key_down_and_up_exact_bytes", t_guestmon_key_down_and_up_exact_bytes},
            {"guestmon_closed_key_table_pinned", t_guestmon_closed_key_table_pinned},
            {"guestmon_bad_requests_refused_without_sending", t_guestmon_bad_requests_refused_without_sending},
            {"guestmon_init_refuses_bad_config", t_guestmon_init_refuses_bad_config})
