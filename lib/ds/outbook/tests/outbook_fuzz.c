#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/ds/outbook/tests/outbook_plain.h"

enum { HEAD = 3, ROWS = 24, LIMIT_UNIT = 8, WAIT_S = 9000, SIZE_UNIT = 6, WORKSPACES = 4, ROUNDS = 100, HUGE_SHIFT = 40 };

static outbook_plain g_plain;
static uint64_t g_now_s;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static outbook_step step_of(uint8_t first, uint8_t second) {
    uint32_t rest = first / OUTBOOK_PLAIN_ACTIONS;
    uint32_t number = second % OUTBOOK_PLAIN_OUTPUTS;
    uint32_t extra = second / OUTBOOK_PLAIN_OUTPUTS;
    uint64_t size = UINT64_C(0) + number * SIZE_UNIT + (extra == 6 ? 1 : 0);
    if (extra == 5) size = (UINT64_C(1) << HUGE_SHIFT) + number;
    return (outbook_step){
        .action = (outbook_action)(first % OUTBOOK_PLAIN_ACTIONS),
        .number = number,
        .size = size,
        .workspace = rest % WORKSPACES,
        .now_s = g_now_s,
        .place = extra % 2 == 0 ? OUTBOOK_MEMORY : OUTBOOK_DISK,
    };
}

static void let_all_go(void) {
    outbook_step step = {.action = OUTBOOK_PLAIN_UNPIN, .now_s = g_now_s};
    for (step.number = 0; step.number < OUTBOOK_PLAIN_OUTPUTS; step.number++) {
        while (g_plain.rows[step.number].pins != 0) require(outbook_plain_step(&g_plain, &step));
    }
    step = (outbook_step){.action = OUTBOOK_PLAIN_CARRY, .now_s = g_now_s};
    for (uint32_t round = 0; round < ROUNDS; round++) require(outbook_plain_step(&g_plain, &step));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    outbook_order order;
    if (size < HEAD) return 0;
    g_now_s = 0;
    outbook_plain_begin(&g_plain, data[0] % (ROWS + 1u), UINT64_C(1) * data[1] * LIMIT_UNIT, UINT64_C(1) * data[2] * LIMIT_UNIT);
    for (size_t place = HEAD; place + 1 < size; place += 2) {
        outbook_step step = step_of(data[place], data[place + 1]);
        g_now_s += UINT64_C(1) * (data[place] / OUTBOOK_PLAIN_ACTIONS / WORKSPACES) * WAIT_S;
        require(outbook_plain_step(&g_plain, &step));
    }
    let_all_go();
    require(!outbook_next(&g_plain.book, g_now_s, &order));
    require(g_plain.book.held[OUTBOOK_MEMORY] <= g_plain.book.limits[OUTBOOK_MEMORY]);
    require(g_plain.book.held[OUTBOOK_DISK] <= g_plain.book.limits[OUTBOOK_DISK]);
    return 0;
}
