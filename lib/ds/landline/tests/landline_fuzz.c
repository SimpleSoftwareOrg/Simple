#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/landline/landline.h"

enum { RECORD = 2, FACTS = 1024, KINDS = 8, NEAR = 3, SPREAD = 80, CHECKS = 20, HALF = 128 };

static landline g_line;
static landline g_before;
static landline g_again;
static landline_fact g_facts[FACTS];
static uint32_t g_accepted;
static uint64_t g_digests[LANDLINE_CHANGES + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t seat_of(uint8_t detail) {
    return g_line.count == 0 || detail >= HALF ? detail : g_line.changes[detail % g_line.count].seat;
}

static uint32_t new_seat(uint8_t detail) {
    return g_line.newest_seat + 1u + detail / SPREAD - (detail % NEAR == 0 ? 1u : 0u);
}

static uint32_t depth_of(landline_kind kind, uint8_t detail) {
    return kind == LANDLINE_LANDED && detail < HALF ? g_line.landing : detail % (g_line.count + 1u);
}

static landline_fact fact_of(uint8_t kind, uint8_t detail) {
    landline_fact fact = {.kind = (landline_kind)(kind % KINDS)};
    fact.seat = fact.kind == LANDLINE_JOINED ? new_seat(detail) : seat_of(detail);
    fact.change = detail % SPREAD;
    fact.repair = kind >= HALF;
    fact.digest = landline_digest(&g_line, depth_of(fact.kind, detail));
    fact.main_number = g_line.main_number + detail % NEAR;
    fact.check = detail % CHECKS;
    fact.time_s = detail;
    return fact;
}

static void check_pair(const landline_change *ahead, const landline_change *change) {
    require(ahead->seat != change->seat && ahead->change != change->change);
    require(ahead->repair > change->repair || (ahead->repair == change->repair && ahead->place < change->place));
}

static void check_order(void) {
    require(g_line.count <= LANDLINE_CHANGES && g_line.landing <= g_line.count);
    for (uint32_t index = 0; index < g_line.count; index++) {
        const landline_change *change = &g_line.changes[index];
        require(change->seat != 0 && change->seat <= g_line.newest_seat);
        for (uint32_t other = 0; other < index; other++) check_pair(&g_line.changes[other], change);
    }
}

static void check_marks(void) {
    require(g_line.mark_count <= LANDLINE_MARKS);
    for (uint32_t index = 0; index < g_line.mark_count; index++) {
        for (uint32_t other = 0; other < index; other++) require(g_line.marks[index].check != g_line.marks[other].check);
    }
}

static void check_landed(void) {
    uint32_t depth = g_before.landing;
    require(depth != 0 && g_line.count == g_before.count - depth && g_line.landing == 0 && g_line.mark_count == 0);
    for (uint32_t left = 0; left <= g_line.count; left++) require(landline_digest(&g_line, left) == g_digests[left + depth]);
}

static void check_refold(void) {
    memset(&g_again, 0, sizeof g_again);
    for (uint32_t index = 0; index < g_accepted; index++) require(landline_apply(&g_again, &g_facts[index]) == LANDLINE_APPLIED);
    require(memcmp(&g_again, &g_line, sizeof g_line) == 0);
}

static void step(const landline_fact *fact) {
    memcpy(&g_before, &g_line, sizeof g_before);
    for (uint32_t depth = 0; depth <= g_line.count; depth++) g_digests[depth] = landline_digest(&g_line, depth);
    if (landline_apply(&g_line, fact) != LANDLINE_APPLIED) {
        require(memcmp(&g_line, &g_before, sizeof g_line) == 0);
        return;
    }
    require(landline_apply(&g_line, fact) != LANDLINE_APPLIED);
    g_facts[g_accepted] = *fact;
    g_accepted++;
    check_order();
    check_marks();
    if (fact->kind == LANDLINE_LANDED) check_landed();
}

static void begin(uint32_t main_number, uint32_t count) {
    memset(&g_line, 0, sizeof g_line);
    g_accepted = 0;
    step(&(landline_fact){.kind = LANDLINE_MAIN_MOVED, .main_number = main_number});
    for (uint32_t seat = 1; seat <= count; seat++) step(&(landline_fact){.kind = LANDLINE_JOINED, .seat = seat, .change = SPREAD + seat});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t start = size == 0 ? 0 : data[0];
    begin(start / HALF, start % (LANDLINE_CHANGES + 1u));
    for (size_t at = 1; at + RECORD <= size && g_accepted < FACTS; at += RECORD) {
        landline_fact fact = fact_of(data[at], data[at + 1u]);
        step(&fact);
    }
    check_refold();
    return 0;
}
