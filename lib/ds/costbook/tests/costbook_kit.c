#include "lib/ds/costbook/tests/costbook_kit.h"

#include <string.h>

enum { GUARD_BYTE = 0xA5, ROWS = KIT_CAPACITY + 2 };

static costbook_row g_rows[ROWS];
static uint32_t g_capacity;
static uint32_t g_clock;

void costbook_kit_begin(uint32_t capacity) {
    memset(g_rows, GUARD_BYTE, sizeof g_rows);
    memset(g_rows + 1, 0, capacity * sizeof g_rows[0]);
    g_capacity = capacity;
    g_clock = 0;
}

demand kit_nothing(void) {
    demand nothing;
    memset(&nothing, 0xff, sizeof nothing);
    return nothing;
}

demand costbook_kit_run(uint32_t run_ms) {
    demand used = kit_nothing();
    used.run_ms = run_ms;
    return used;
}

demand costbook_kit_memory(uint32_t memory_kib) {
    demand used = kit_nothing();
    used.memory_kib = memory_kib;
    return used;
}

costbook_end costbook_kit_end(uint64_t kind, demand used) {
    g_clock++;
    return (costbook_end){.kind = kind, .job_class = KIT_CLASS, .speed_milli = 1000, .ended_at = g_clock, .used = used};
}

costbook_question costbook_kit_question(uint64_t kind) {
    return (costbook_question){.kind = kind,
                               .job_class = KIT_CLASS,
                               .largest_memory_kib = DEMAND_UNKNOWN,
                               .largest_space_kib = DEMAND_UNKNOWN,
                               .first = kit_nothing()};
}

bool costbook_kit_add(const costbook_end *end) {
    return costbook_add(g_rows + 1, g_capacity, end);
}

bool kit_add_used(uint64_t kind, demand used) {
    costbook_end end = costbook_kit_end(kind, used);
    return costbook_kit_add(&end);
}

kit_answer costbook_kit_ask(const costbook_question *question) {
    kit_answer answer;
    answer.source = costbook_expect(g_rows + 1, g_capacity, question, &answer.value);
    return answer;
}

kit_answer costbook_kit_ask_kind(uint64_t kind) {
    costbook_question question = costbook_kit_question(kind);
    return costbook_kit_ask(&question);
}

uint32_t kit_used_rows(void) {
    static const costbook_row empty;
    uint32_t used = 0;
    for (uint32_t index = 1; index <= g_capacity; index++) used += memcmp(&g_rows[index], &empty, sizeof empty) != 0 ? 1u : 0u;
    return used;
}

bool kit_outside_untouched(void) {
    static costbook_row guard;
    memset(&guard, GUARD_BYTE, sizeof guard);
    for (uint32_t index = g_capacity + 1; index < ROWS; index++) {
        if (memcmp(&g_rows[index], &guard, sizeof guard) != 0) return false;
    }
    return memcmp(&g_rows[0], &guard, sizeof guard) == 0;
}
