#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_host.h"

enum { IMPORTED_RECORDS = 2 };

static evreplay_report report;
static kit_model model;

static evreplay_rc replay_with(const ev_application *application, bool fold_only) {
    evreplay_config config = kit_config(application);
    config.fold_only = fold_only;
    return replay_kit_replay(&config, &report);
}

static bool deliver_mark(void) {
    evlink_delivery delivery;
    rawfile_origin origin;
    unsigned char payload[KIT_PAYLOAD_MAX];
    evstep_input input = {FRONT, true, &origin, {0, 0, 0, 0, 0, 0}, payload};
    if (evlink_peek(host_links(), FRONT, &delivery) != EVLINK_OK) return false;
    origin = (rawfile_origin){delivery.record.system, delivery.record.head.seq, delivery.record.offset, 0};
    memcpy(payload, delivery.record.payload, delivery.record.head.len);
    input.head = (ev_head){delivery.record.head.len, delivery.kind, 0, host.next_seq[FRONT], 0,
                           delivery.record.head.time_us};
    if (!host_step(&input)) return false;
    evlink_take(host_links(), FRONT);
    return true;
}

static bool served(const kit_ask *asks, uint32_t count) {
    host_setup setup = kit_setup(&replay_app);
    if (!host_open(&setup)) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (!host_push(&asks[index])) return false;
    }
    if (!host_run_idle()) return false;
    host_close();
    return true;
}

static bool imported_then_served(void) {
    desk_ask ask = {1, 50, ASK_FORWARD, 0};
    desk_reply reply = {1, 999};
    kit_ask asks[1] = {kit_ask_of(8, 80, ASK_FORWARD)};
    if (!replay_kit_start() || !conv_create()) return false;
    if (!conv_event(FRONT, DESK_ASK, 0, kit_bytes(&ask, sizeof ask))) return false;
    if (!conv_event(FRONT, DESK_REPLY, 1, kit_bytes(&reply, sizeof reply)) || !conv_commit()) return false;
    if (!conv_end_import(2)) return false;
    conv_close();
    return served(asks, 1);
}

static bool unrouted_then_served(void) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask plain = kit_ask_of(2, 20, ASK_FORWARD);
    if (!replay_kit_start() || !host_open(&setup)) return false;
    if (!deliver_mark() || !host_push(&plain) || !host_run_idle()) return false;
    host_close();
    return true;
}

static bool refused_then_served(void) {
    kit_ask asks[3] = {kit_ask_of(1, 10, ASK_REFUSE), kit_ask_of(2, 20, ASK_FORWARD), kit_ask_of(3, 30, ASK_FORWARD)};
    return replay_kit_start() && served(asks, 3);
}

static void check_same_and_carried(ctest_t *test, const ev_application *application) {
    CHECK_EQ_I64(test, replay_with(application, false), EVREPLAY_SAME);
    CHECK(test, report.steps > 0);
    CHECK(test, kit_replayed()->carry.known);
    CHECK(test, kit_model_fold(&model));
    CHECK(test, kit_states_match(&model));
}

static void t_a_replay_ending_in_a_step_keeps_the_carry(ctest_t *test) {
    kit_ask asks[2] = {kit_ask_of(4, 40, ASK_FORWARD), kit_ask_of(5, 50, ASK_FORWARD)};
    CHECK(test, replay_kit_start() && served(asks, 2));
    check_same_and_carried(test, &replay_app);
}

static void t_a_fold_only_replay_carries_nothing(ctest_t *test) {
    kit_ask asks[2] = {kit_ask_of(4, 40, ASK_FORWARD), kit_ask_of(5, 50, ASK_FORWARD)};
    CHECK(test, replay_kit_start() && served(asks, 2));
    CHECK_EQ_I64(test, replay_with(&replay_app, true), EVREPLAY_SAME);
    CHECK(test, !kit_replayed()->carry.known);
}

static void t_steps_after_an_imported_range_replay_same(ctest_t *test) {
    CHECK(test, imported_then_served());
    check_same_and_carried(test, &replay_app);
    CHECK_EQ_U64(test, report.imported, IMPORTED_RECORDS);
}

static void t_a_step_after_a_removed_routes_record_replays_same(ctest_t *test) {
    CHECK(test, unrouted_then_served());
    check_same_and_carried(test, &replay_app_unmarked);
    CHECK_EQ_U64(test, report.unrouted, 1);
}

static void t_steps_after_a_refused_step_and_its_refold_replay_same(ctest_t *test) {
    CHECK(test, refused_then_served());
    check_same_and_carried(test, &replay_app);
    CHECK_EQ_U64(test, model.book.refused, 1);
}

static void t_a_second_replay_in_the_same_handle_starts_without_a_carry(ctest_t *test) {
    kit_ask asks[2] = {kit_ask_of(4, 40, ASK_FORWARD), kit_ask_of(5, 50, ASK_FORWARD)};
    CHECK(test, replay_kit_start() && served(asks, 2));
    check_same_and_carried(test, &replay_app);
    check_same_and_carried(test, &replay_app);
}

CTEST_SUITE("evreplay_carry", {"a_replay_ending_in_a_step_keeps_the_carry", t_a_replay_ending_in_a_step_keeps_the_carry},
            {"a_fold_only_replay_carries_nothing", t_a_fold_only_replay_carries_nothing},
            {"steps_after_an_imported_range_replay_same", t_steps_after_an_imported_range_replay_same},
            {"a_step_after_a_removed_routes_record_replays_same", t_a_step_after_a_removed_routes_record_replays_same},
            {"steps_after_a_refused_step_and_its_refold_replay_same",
             t_steps_after_a_refused_step_and_its_refold_replay_same},
            {"a_second_replay_in_the_same_handle_starts_without_a_carry",
             t_a_second_replay_in_the_same_handle_starts_without_a_carry})
