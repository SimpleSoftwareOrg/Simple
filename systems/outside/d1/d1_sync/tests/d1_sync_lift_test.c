#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { PAYLOAD_BYTES = 512, LOW_TAG = 7, HIGH_TAG = 9, MISSING = D1_SYNC_STREAM_RESV_MISSING };

typedef struct lifted_input {
    uint16_t kind;
    uint32_t bytes;
} lifted_input;

static const lifted_input lifted_inputs[] = {
    {BENCH_RUN_WANTED, sizeof(sync_run_wanted)},
    {OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, sizeof(reservations_requested)},
    {OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, sizeof(reservations_outcome)},
    {OUTSIDE_FOREIGN_RESERVATIONS_FAILED, sizeof(reservations_outcome)},
    {OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN, sizeof(reservations_forgotten)},
    {OUTSIDE_FOREIGN_RESERVATIONS_SET, sizeof(reservations_core)},
};

static unsigned char payload[PAYLOAD_BYTES];
static d1_sync_sync image;

static uint32_t wake_now(void) {
    return d1_sync_bench_sync()->wake_s;
}

static uint32_t need_now(void) {
    return d1_sync_need(d1_sync_bench_sync(), bench_venue(), d1_sync_bench_now() * 1000000).seconds;
}

static bool quiet_and_waiting(void) {
    return d1_sync_bench_reset() && d1_sync_bench_quiet() && d1_sync_bench_tick(0) && wake_now() == BENCH_FAR - 1;
}

static bool missing_going_after(uint8_t tag, bool from_lowest) {
    d1_arg_missing from;
    memset(&from, 0, sizeof from);
    d1_sync_bench_id(tag, from.after);
    from.from_lowest = from_lowest ? 1 : 0;
    image = *d1_sync_bench_sync();
    memcpy(image.stream[MISSING].next, &from, sizeof from);
    image.stream[MISSING].going = D1_SYNC_GOING_PAGES;
    return d1_sync_bench_preset(&image);
}

static bool quiet_with_one_mirror(void) {
    return d1_sync_bench_reset() && d1_sync_bench_quiet() && d1_sync_bench_mirror(HIGH_TAG, BENCH_NOW, BENCH_PARTY);
}

static void t_every_linked_input_asks_a_wake_in_a_second(ctest_t *test) {
    for (size_t index = 0; index < sizeof lifted_inputs / sizeof lifted_inputs[0]; index++) {
        CHECK(test, lifted_inputs[index].bytes <= sizeof payload);
        CHECK(test, quiet_and_waiting());
        CHECK_EQ_I64(test, d1_sync_bench_step(lifted_inputs[index].kind, payload, lifted_inputs[index].bytes, true),
                     EVTEST_OK);
        CHECK_EQ_U64(test, wake_now(), 1);
    }
}

static void t_a_missing_page_going_after_a_lower_id_is_work_now(ctest_t *test) {
    CHECK(test, quiet_with_one_mirror() && missing_going_after(LOW_TAG, false));
    CHECK_EQ_U64(test, need_now(), 1);
}

static void t_a_missing_page_going_from_the_lowest_is_work_now(ctest_t *test) {
    CHECK(test, quiet_with_one_mirror() && missing_going_after(HIGH_TAG, true));
    CHECK_EQ_U64(test, need_now(), 1);
}

static void t_a_missing_page_past_the_last_id_waits_for_its_count(ctest_t *test) {
    CHECK(test, quiet_with_one_mirror() && missing_going_after(HIGH_TAG, false));
    CHECK_EQ_U64(test, need_now(), BENCH_FAR);
}

CTEST_SUITE("d1_sync_lift",
            {"every_linked_input_asks_a_wake_in_a_second", t_every_linked_input_asks_a_wake_in_a_second},
            {"a_missing_page_going_after_a_lower_id_is_work_now", t_a_missing_page_going_after_a_lower_id_is_work_now},
            {"a_missing_page_going_from_the_lowest_is_work_now", t_a_missing_page_going_from_the_lowest_is_work_now},
            {"a_missing_page_past_the_last_id_waits_for_its_count",
             t_a_missing_page_past_the_last_id_waits_for_its_count})
