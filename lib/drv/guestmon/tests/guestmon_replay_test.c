#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/guestmon/tests/kit.h"

static const char rep_greeting[] = "{\"QMP\":{\"version\":{\"qemu\":{\"major\":8,\"minor\":2,\"micro\":0}}}}";
static const char rep_caps_ok[] = "{\"return\":{},\"id\":1}";

static void t_guestmon_replay_produces_no_io(ctest_t *test) {
    const qmpsim_step steps[] = {
        {QMPSIM_STEP_LINE, core_str_from_cstr(rep_greeting)},
        {QMPSIM_STEP_LINE, core_str_from_cstr(rep_caps_ok)},
    };
    const qmpsim_step reply = {QMPSIM_STEP_LINE, core_str_from_cstr("{\"return\":{},\"id\":2}")};
    guestmon_kit_reset(steps, 2u, 0u);
    CHECK(test, guestmon_kit_start());
    guestmon_kit_turn();
    guestmon_kit_turn();
    CHECK(test, guestmon_kit_push_move(99u, 100u, 200u));
    CHECK(test, guestmon_kit_run());
    guestmon_kit_set_steps(&reply, 1u);
    guestmon_kit_turn();
    uint32_t before_total = guestmon_kit_state()->total;
    CHECK_EQ_U64(test, before_total, 2u);
    CHECK(test, guestmon_kit_reopen_no_io());
    CHECK_EQ_U64(test, guestmon_kit_state()->total, before_total);
    CHECK_EQ_U64(test, guestmon_kit.peer.connect_calls, 0u);
    CHECK_EQ_U64(test, guestmon_kit.peer.send_calls, 0u);
    CHECK_EQ_U64(test, guestmon_kit.peer.recv_calls, 0u);
    CHECK_EQ_U64(test, guestmon_kit_recorded().len, 0u);
}

static void t_guestmon_again_redelivery_causes_no_io(ctest_t *test) {
    const qmpsim_step steps[] = {
        {QMPSIM_STEP_LINE, core_str_from_cstr(rep_greeting)},
        {QMPSIM_STEP_LINE, core_str_from_cstr(rep_caps_ok)},
    };
    guestmon_kit_reset(steps, 2u, 0u);
    CHECK(test, guestmon_kit_start());
    guestmon_kit_turn();
    guestmon_kit_turn();
    guestmon_kit_clear_recorded();
    guestmon_pointer_move req = {.request_num = 50u, .pos_x = 10u, .pos_y = 20u, .reserved = {0}};
    CHECK(test, guestmon_kit_deliver_raw(KIT_OUT_MOVE, &req, sizeof req, true));
    guestmon_kit_turn();
    CHECK_EQ_U64(test, guestmon_kit_recorded().len, 0u);
    CHECK(test, !guestmon_in_flight(&guestmon_kit.monitor));
}

CTEST_SUITE("guestmon_replay",
            {"guestmon_replay_produces_no_io", t_guestmon_replay_produces_no_io},
            {"guestmon_again_redelivery_causes_no_io", t_guestmon_again_redelivery_causes_no_io})
