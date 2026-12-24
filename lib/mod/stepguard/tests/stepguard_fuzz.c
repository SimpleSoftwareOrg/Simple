#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/stepguard/tests/guardbench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OPS_MAX = 64, OP_BYTES = 2, OPS = 8, GAPS = 8, KINDS = GUARDBENCH_ASKS + 1 };

typedef struct model_slot {
    uint64_t opened_s;
    int64_t first_us;
    uint32_t count;
    uint32_t refused[KINDS];
} model_slot;

typedef struct model {
    model_slot slots[OPS_MAX];
    model_slot fresh;
    uint32_t slot_count;
    uint32_t episode;
    uint32_t limit;
    uint32_t refused[KINDS];
    uint64_t now_s;
    uint64_t calm_from_s;
    uint32_t many;
    uint32_t quiet;
    bool told;
} model;

static const uint32_t gaps[GAPS] = {0, 1, 29, 58, 59, 60, 598, 599};
static model wanted;

static void require(bool holds) {
    if (!holds) abort();
}

static void model_add(model_slot *slot, const model_slot *more) {
    if (slot->count == 0) slot->first_us = more->first_us;
    slot->count += more->count;
    for (uint32_t kind = 0; kind < KINDS; kind++) slot->refused[kind] += more->refused[kind];
}

static model_slot model_window(void) {
    model_slot window = {0};
    for (uint32_t index = 0; index < wanted.slot_count; index++) {
        if (wanted.now_s - wanted.slots[index].opened_s < STEPGUARD_WINDOW_S) model_add(&window, &wanted.slots[index]);
    }
    if (wanted.fresh.count != 0) model_add(&window, &wanted.fresh);
    return window;
}

static void model_take_fresh(void) {
    if (wanted.fresh.count == 0) return;
    if (wanted.slot_count == 0 || wanted.now_s - wanted.slots[wanted.slot_count - 1].opened_s >= STEPGUARD_SLOT_S) {
        wanted.slots[wanted.slot_count++].opened_s = wanted.now_s;
    }
    model_add(&wanted.slots[wanted.slot_count - 1], &wanted.fresh);
    memset(&wanted.fresh, 0, sizeof wanted.fresh);
    wanted.calm_from_s = wanted.now_s;
}

static uint32_t model_kinds(void) {
    uint32_t kinds = 0;
    for (uint32_t kind = 0; kind < KINDS; kind++) kinds += wanted.refused[kind] != 0 ? 1u : 0u;
    return kinds;
}

static void check_kind(const model_slot *window, const stepguard_many *many) {
    uint32_t named = many->kind == GUARDBENCH_TICK ? GUARDBENCH_ASKS : many->kind - (uint32_t)GUARDBENCH_ASK;
    require(named < KINDS && many->of_kind != 0 && many->of_kind <= window->refused[named]);
    if (model_kinds() > STEPGUARD_KINDS) return;
    require(many->of_kind == window->refused[named]);
    for (uint32_t other = 0; other < KINDS; other++) require(window->refused[other] <= window->refused[named]);
}

static void model_report(void) {
    const model_slot window = model_window();
    const stepguard_many *many = &guardbench_told.last_many;
    if (wanted.told || window.count < wanted.limit) return;
    wanted.told = true;
    wanted.many++;
    require(guardbench_told.many == wanted.many && many->count == window.count && many->since_us == window.first_us);
    require(many->system == GUARDBENCH_SYSTEM);
    check_kind(&window, many);
}

static void model_time(uint32_t missed) {
    wanted.now_s += (uint64_t)missed + 1u;
    model_take_fresh();
}

static bool model_calm(void) {
    return wanted.now_s - wanted.calm_from_s >= STEPGUARD_WINDOW_S;
}

static void op_tick(uint8_t pick) {
    uint32_t missed = gaps[pick % GAPS];
    require(guardbench_tick(missed));
    model_time(missed);
    if (model_calm()) {
        if (wanted.told) wanted.quiet++;
        wanted.told = false;
        wanted.episode = 0;
    }
    model_report();
}

static void model_refused(uint32_t row) {
    if (wanted.fresh.count == 0) wanted.fresh.first_us = guardbench_now_us;
    wanted.fresh.count++;
    wanted.fresh.refused[row]++;
    wanted.episode++;
    wanted.refused[row]++;
}

static void op_refused_tick(uint8_t pick) {
    uint32_t missed = gaps[pick % GAPS];
    require(guardbench_refuse_tick(missed));
    model_time(missed);
    if (model_calm() && !wanted.told) wanted.episode = 0;
    model_refused(GUARDBENCH_ASKS);
}

static void op_refuse(uint8_t pick) {
    uint16_t ask = pick % GUARDBENCH_ASKS;
    require(guardbench_refuse(ask, pick < UINT8_MAX / 2 ? GUARDBENCH_UNDECLARED : GUARDBENCH_UNRESERVED));
    model_refused(ask);
}

static void op_start(void) {
    require(guardbench_start());
    model_report();
}

static void op_foreign(uint8_t pick) {
    ev_step_refused refused;
    memset(&refused, pick, sizeof refused);
    memset(refused.reserved, 0, sizeof refused.reserved);
    require(guardbench_fold(EV_KIND_STEP_REFUSED, &refused, sizeof refused) == EVTEST_OK);
}

static void check_rows(void) {
    uint32_t held = 0;
    uint32_t refused = 0;
    for (uint16_t ask = 0; ask < GUARDBENCH_ASKS; ask++) {
        const stepguard_row *row = guardbench_row(ask);
        refused += wanted.refused[ask];
        require(row->total == 0 || (row->total >= wanted.refused[ask] && row->total - row->borrowed <= wanted.refused[ask]));
        require(guardbench_recent(ask) <= row->total - row->borrowed);
    }
    refused += wanted.refused[GUARDBENCH_ASKS];
    for (uint32_t index = 0; index < STEPGUARD_KINDS; index++) held += guardbench_counts()->rows[index].total;
    require(held == refused);
}

static void check_state(void) {
    const stepguard_counts *counts = guardbench_counts();
    require(guardbench_told.many == wanted.many && guardbench_told.quiet == wanted.quiet);
    require(counts->told == (wanted.told ? 1u : 0u) && counts->episode == wanted.episode && counts->fresh.count == wanted.fresh.count);
    check_rows();
}

static void run_op(uint8_t which, uint8_t pick) {
    switch (which % OPS) {
        case 0:
        case 1: op_tick(pick); break;
        case 2: op_refused_tick(pick); break;
        case 3: op_start(); break;
        case 4: op_foreign(pick); break;
        default: op_refuse(pick); break;
    }
    check_state();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static stepguard_counts before;
    size_t ops = size / OP_BYTES < OPS_MAX ? size / OP_BYTES : OPS_MAX;
    if (ops == 0) return 0;
    memset(&wanted, 0, sizeof wanted);
    wanted.limit = data[0] % STEPGUARD_LIMIT_MAX + 1u;
    wanted.now_s = STEPGUARD_WINDOW_S;
    require(guardbench_open(wanted.limit) && guardbench_start());
    for (size_t index = 1; index < ops; index++) run_op(data[index * OP_BYTES], data[index * OP_BYTES + 1u]);
    before = *guardbench_counts();
    require(evtest_kit_refold(&guardbench_kit) == EVTEST_OK);
    require(memcmp(&before, guardbench_counts(), sizeof before) == 0);
    return 0;
}
