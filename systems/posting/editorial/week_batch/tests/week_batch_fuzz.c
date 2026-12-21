#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/editorial/week_batch/week_batch.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static week_batch_state week_batch_fuzz_state;

static void week_batch_fuzz_require(bool holds) {
    if (!holds) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    ev_head head;
    week_batch_init(&week_batch_fuzz_state);
    memset(&head, 0, sizeof head);
    head.kind = EDITORIAL_WEEK_BATCH_RELEASED;
    head.len = (uint32_t)(size > 4096u ? 4096u : size);
    (void)week_batch_fold(&week_batch_fuzz_state, &head, size > 0 ? data : NULL);
    head.kind = EDITORIAL_CLOCK_WAKE;
    if (head.len == sizeof(clock_wake)) {
        (void)week_batch_fold(&week_batch_fuzz_state, &head, data);
    }
    head.kind = EDITORIAL_CLOCK_TICK;
    if (head.len == sizeof(clock_tick)) {
        (void)week_batch_fold(&week_batch_fuzz_state, &head, data);
    }
    week_batch_fuzz_require(week_batch_count(&week_batch_fuzz_state) <= 1u);
    return 0;
}
