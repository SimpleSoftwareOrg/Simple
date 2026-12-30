#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { PAYLOAD_BYTES = 512, QUIET_LEFT = 100000 };

typedef struct lifted_input {
    uint16_t kind;
    uint32_t bytes;
} lifted_input;

static const lifted_input lifted_inputs[] = {
    {BENCH_RUN_WANTED, sizeof(sync_run_wanted)},
    {OUTSIDE_FOREIGN_POS_GROUP_SET, sizeof(pos_group)},
    {OUTSIDE_FOREIGN_POS_CHANGE_SET, sizeof(pos_change_set)},
    {OUTSIDE_FOREIGN_POS_CATEGORY_SET, sizeof(pos_category_set)},
    {OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, sizeof(pos_category_change_set)},
    {OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED, sizeof(pos_category_applied)},
    {OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, sizeof(calendar_event_set)},
};

static unsigned char payload[PAYLOAD_BYTES];

static bool quiet_and_waiting(void) {
    return icash_sync_bench_reset() && bench_quiet() && icash_sync_bench_tick(0) && bench_sync()->wake_s == QUIET_LEFT - 1;
}

static void t_every_linked_input_asks_a_wake_in_a_second(ctest_t *test) {
    for (size_t index = 0; index < sizeof lifted_inputs / sizeof lifted_inputs[0]; index++) {
        CHECK(test, lifted_inputs[index].bytes <= sizeof payload);
        CHECK(test, quiet_and_waiting());
        CHECK_EQ_I64(test, icash_sync_bench_step(lifted_inputs[index].kind, payload, lifted_inputs[index].bytes, true),
                     EVTEST_OK);
        CHECK_EQ_U64(test, bench_sync()->wake_s, 1);
    }
}

static void t_a_linked_input_keeps_a_wake_already_due(ctest_t *test) {
    CHECK(test, icash_sync_bench_reset() && icash_sync_bench_start() == EVTEST_OK);
    CHECK_EQ_U64(test, bench_sync()->wake_s, 1);
    CHECK_EQ_I64(test, icash_sync_bench_step(OUTSIDE_FOREIGN_POS_GROUP_SET, payload, sizeof(pos_group), true),
                 EVTEST_OK);
    CHECK_EQ_U64(test, bench_sync()->wake_s, 1);
}

CTEST_SUITE("icash_sync_lift",
            {"every_linked_input_asks_a_wake_in_a_second", t_every_linked_input_asks_a_wake_in_a_second},
            {"a_linked_input_keeps_a_wake_already_due", t_a_linked_input_keeps_a_wake_already_due})
