#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { PAYLOAD_BYTES = 512, FAR_S = 900 };

typedef struct lifted_input {
    uint16_t kind;
    uint32_t bytes;
} lifted_input;

static const lifted_input lifted_inputs[] = {
    {BENCH_RUN_WANTED, sizeof(sync_run_wanted)},
    {OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET, sizeof(bank_cardpay_sale)},
    {OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO, sizeof(bank_cardpay_mark)},
    {OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, sizeof(calendar_event_set)},
    {OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, sizeof(calendar_drop_event)},
};

static unsigned char payload[PAYLOAD_BYTES];

static void far_wake(viva_sync_sync *image) {
    image->wake_s = FAR_S;
}

static void one_wake(viva_sync_sync *image) {
    image->wake_s = 1;
}

static bool quiet_and(void (*change)(viva_sync_sync *image)) {
    return viva_sync_bench_reset() && viva_sync_bench_quiet() && bench_edit(change);
}

static void t_every_linked_input_asks_a_wake_in_a_second(ctest_t *test) {
    for (size_t index = 0; index < sizeof lifted_inputs / sizeof lifted_inputs[0]; index++) {
        CHECK(test, lifted_inputs[index].bytes <= sizeof payload);
        CHECK(test, quiet_and(far_wake));
        CHECK_EQ_I64(test, viva_sync_bench_step(lifted_inputs[index].kind, payload, lifted_inputs[index].bytes, true),
                     EVTEST_OK);
        CHECK_EQ_U64(test, viva_sync_bench_sync()->wake_s, 1);
    }
}

static void t_a_linked_input_behind_a_wake_of_1_posts_nothing(ctest_t *test) {
    for (size_t index = 0; index < sizeof lifted_inputs / sizeof lifted_inputs[0]; index++) {
        CHECK(test, quiet_and(one_wake));
        CHECK_EQ_I64(test, viva_sync_bench_deliver(lifted_inputs[index].kind, payload, lifted_inputs[index].bytes, true),
                     EVTEST_OK);
        CHECK_EQ_U64(test, viva_sync_bench_outputs() + evtest_wake_count(&viva_sync_bench_kit()->bench), 0);
    }
}

CTEST_SUITE("viva_sync_lift",
            {"every_linked_input_asks_a_wake_in_a_second", t_every_linked_input_asks_a_wake_in_a_second},
            {"a_linked_input_behind_a_wake_of_1_posts_nothing", t_a_linked_input_behind_a_wake_of_1_posts_nothing})
