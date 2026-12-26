#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/tests/landline_model.h"

enum { START = 2, RECORD = 2, FACTS = 1024, KINDS = LANDLINE_PUT_FIRST + 1, NEAR = 3, SPREAD = 80, CHECKS = 20, HALF = 128, PARTS = 16, CLASSES = 4 };

static landline g_line;
static landline g_before;
static landline g_again;
static landline_model g_model;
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
    bool closes = kind == LANDLINE_LANDED || kind == LANDLINE_LANDING_REFUSED;
    return closes && detail < HALF ? g_line.landing : detail % (landline_waiting(&g_line) + 1u);
}

static const landline_build *row_of(uint8_t detail) {
    uint32_t rows = 0;
    while (rows < LANDLINE_BUILDS && g_line.builds[rows].number != 0) rows++;
    return &g_line.builds[rows == 0 ? 0 : detail % rows];
}

static uint32_t build_of(landline_kind kind, uint8_t detail) {
    if (kind == LANDLINE_BUILD_STARTED) return g_line.newest_build + (detail >= HALF + SPREAD ? 0u : 1u);
    return detail / PARTS == 0 ? detail : row_of(detail)->number;
}

static uint32_t check_of(uint8_t kind, uint8_t detail) {
    if (kind % KINDS != LANDLINE_RED_CLEARED) return detail % CHECKS;
    return row_of(detail)->named_reds[kind / KINDS % LANDLINE_NAMED_REDS];
}

static void add_build(landline_fact *fact, uint8_t kind, uint8_t detail) {
    fact->build = build_of(fact->kind, detail);
    fact->depth = depth_of(fact->kind, detail);
    fact->how = (landline_how)(kind / PARTS % (LANDLINE_VOID + 2));
    fact->reds = detail % CHECKS;
    for (uint32_t index = 0; index < LANDLINE_NAMED_REDS; index++) fact->named_reds[index] = (kind + index) % CHECKS;
}

static landline_fact fact_of(uint8_t kind, uint8_t detail) {
    landline_fact fact = {.kind = (landline_kind)(kind % KINDS)};
    fact.seat = fact.kind == LANDLINE_JOINED ? new_seat(detail) : seat_of(detail);
    fact.change = detail % SPREAD;
    fact.repair = kind / KINDS % CLASSES;
    fact.alone = kind / KINDS / CLASSES % 2u != 0;
    fact.digest = landline_digest(&g_line, depth_of(fact.kind, detail));
    fact.main_number = g_line.main_number + detail % NEAR;
    fact.check = check_of(kind, detail);
    fact.time_s = detail;
    fact.other_seat = seat_of(kind / KINDS);
    add_build(&fact, kind, detail);
    return fact;
}

static bool in_line(uint32_t seat) {
    for (uint32_t index = 0; index < g_line.count; index++) {
        if (g_line.changes[index].seat == seat) return true;
    }
    return false;
}

static void check_pair(const landline_change *ahead, const landline_change *change) {
    require(ahead->repair > change->repair || (ahead->repair == change->repair && ahead->place < change->place));
}

static void check_change(uint32_t index) {
    const landline_change *change = &g_line.changes[index];
    uint32_t waiting = landline_waiting(&g_line);
    require(change->seat != 0 && change->seat <= g_line.newest_seat);
    require(index < waiting || (change->blocker != change->seat && in_line(change->blocker)));
    if (index != 0 && index != waiting) check_pair(change - 1, change);
    for (uint32_t other = 0; other < index; other++) {
        require(g_line.changes[other].seat != change->seat && g_line.changes[other].change != change->change);
    }
}

static void check_order(void) {
    require(g_line.count <= LANDLINE_CHANGES && g_line.held <= g_line.count && g_line.landing <= landline_waiting(&g_line));
    for (uint32_t index = 0; index < g_line.count; index++) check_change(index);
}

static void check_joined(const landline_fact *fact) {
    uint32_t index = 0;
    while (index < g_line.count && g_line.changes[index].seat != fact->seat) index++;
    require(index < landline_waiting(&g_line) && fact->repair <= LANDLINE_REPAIR_FOR_PRODUCTION);
    require(g_line.changes[index].repair == fact->repair && g_line.changes[index].alone == (fact->alone ? 1u : 0u));
}

static void check_marks(void) {
    require(g_line.mark_count <= LANDLINE_MARKS);
    for (uint32_t index = 0; index < g_line.mark_count; index++) {
        for (uint32_t other = 0; other < index; other++) require(g_line.marks[index].check != g_line.marks[other].check);
    }
}

static void check_builds(void) {
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        const landline_build *build = &g_line.builds[index];
        uint32_t depth;
        if (build->number == 0) continue;
        require(build->digest != 0 && build->number <= g_line.newest_build);
        require(build->reds >= LANDLINE_NAMED_REDS || build->cleared >> build->reds == 0);
        if (landline_depth_of(&g_line, build->digest, &depth)) require(landline_digest(&g_line, depth) == build->digest);
        for (uint32_t other = 0; other < index; other++) require(g_line.builds[other].digest != build->digest);
    }
}

static void check_started(void) {
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        const landline_build *old = &g_before.builds[index];
        uint32_t depth;
        if (old->number == g_line.builds[index].number || old->digest == g_line.builds[index].digest) continue;
        require(!landline_depth_of(&g_before, old->digest, &depth));
    }
}

static void check_landed(void) {
    uint32_t depth = g_before.landing;
    uint32_t behind = landline_waiting(&g_before) - depth;
    uint32_t usual = 0;
    require(depth != 0 && g_line.count == g_before.count - depth && g_line.landing == 0 && g_line.mark_count == 0);
    while (usual < behind && g_line.changes[usual].seat == g_before.changes[usual + depth].seat) usual++;
    require(usual == behind || (g_line.changes[usual].repair != 0 && g_line.changes[usual].blocker != 0));
    for (uint32_t left = 0; left <= usual; left++) require(landline_digest(&g_line, left) == g_digests[left + depth]);
}

static void check_open_landing(void) {
    if (g_line.landing == 0) return;
    require(g_line.main_digest == g_before.main_digest && g_line.held == g_before.held);
    for (uint32_t depth = 0; depth <= landline_waiting(&g_line); depth++) require(landline_digest(&g_line, depth) == g_digests[depth]);
}

static void check_refold(void) {
    memset(&g_again, 0, sizeof g_again);
    for (uint32_t index = 0; index < g_accepted; index++) require(landline_apply(&g_again, &g_facts[index]) == LANDLINE_APPLIED);
    require(memcmp(&g_again, &g_line, sizeof g_line) == 0);
}

static void check_model(const landline_fact *fact, landline_rc answer) {
    if (fact->kind != LANDLINE_RED_CLEARED) require(landline_model_apply(&g_model, fact) == answer);
    require(landline_model_agrees(&g_model, &g_line));
}

static void check_refused_landing(void) {
    g_before.landing = 0;
    require(memcmp(&g_line, &g_before, sizeof g_line) == 0);
}

static void step(const landline_fact *fact) {
    landline_rc answer;
    memcpy(&g_before, &g_line, sizeof g_before);
    for (uint32_t depth = 0; depth <= landline_waiting(&g_line); depth++) g_digests[depth] = landline_digest(&g_line, depth);
    answer = landline_apply(&g_line, fact);
    check_model(fact, answer);
    if (answer != LANDLINE_APPLIED) {
        require(memcmp(&g_line, &g_before, sizeof g_line) == 0);
        return;
    }
    require(landline_apply(&g_line, fact) != LANDLINE_APPLIED);
    g_facts[g_accepted] = *fact;
    g_accepted++;
    check_order();
    check_marks();
    check_builds();
    check_open_landing();
    if (fact->kind == LANDLINE_JOINED) check_joined(fact);
    if (fact->kind == LANDLINE_BUILD_STARTED) check_started();
    if (fact->kind == LANDLINE_LANDED) check_landed();
    if (fact->kind == LANDLINE_LANDING_REFUSED) check_refused_landing();
}

static void begin_change(uint32_t seat) {
    landline_fact fact = {.kind = LANDLINE_JOINED, .seat = seat, .change = SPREAD + seat, .alone = seat % CLASSES == 0};
    if (seat % NEAR == 0) fact.repair = LANDLINE_REPAIR_OF_LATEST;
    if (seat % KINDS == 1) fact.repair = LANDLINE_REPAIR_FOR_PRODUCTION;
    step(&fact);
}

static void begin(uint32_t main_number, uint32_t count) {
    memset(&g_line, 0, sizeof g_line);
    memset(&g_model, 0, sizeof g_model);
    g_accepted = 0;
    step(&(landline_fact){.kind = LANDLINE_MAIN_MOVED, .main_number = main_number});
    for (uint32_t seat = 1; seat <= count; seat++) begin_change(seat);
}

static void begin_builds(uint8_t start) {
    for (uint32_t depth = 0; depth < start % (2u * LANDLINE_BUILDS) && depth < LANDLINE_BUILDS; depth++) {
        landline_fact fact = {.build = depth + 1u, .depth = depth, .how = LANDLINE_DONE};
        fact.reds = (depth + start / LANDLINE_BUILDS) % CHECKS;
        for (uint32_t index = 0; index < LANDLINE_NAMED_REDS; index++) fact.named_reds[index] = index;
        fact.digest = landline_digest(&g_line, depth);
        fact.kind = LANDLINE_BUILD_STARTED;
        step(&fact);
        fact.kind = LANDLINE_BUILD_ENDED;
        if (depth % NEAR != 0) step(&fact);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t start = size == 0 ? 0 : data[0];
    begin(start / HALF, start % (LANDLINE_CHANGES + 1u));
    begin_builds(size < START ? 0 : data[1]);
    for (size_t at = START; at + RECORD <= size && g_accepted < FACTS; at += RECORD) {
        landline_fact fact = fact_of(data[at], data[at + 1u]);
        step(&fact);
    }
    check_refold();
    return 0;
}
