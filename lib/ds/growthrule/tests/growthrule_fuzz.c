#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/growthrule/tests/growthrule_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { AHEAD = 1, NEAR = 2, USUAL = 4, ROWS = 3, HELD_BY = 4, FILLER = 0xA5, VERDICTS = 4 };
enum { NEAR_MS = 100000, NEAR_JOBS = 60, PARTS = 8, DAY = 24, NEAR_BOOKED = 700, NEAR_GROWTH = 60, NEAR_FULL = 2000 };
enum { MOST_BOOKED = 2 * GROWTHRULE_BOOKED_MOST_MILLI };

typedef struct fuzz_input {
    uint32_t flags;
    uint32_t count;
    uint32_t booked_milli;
    uint32_t unknown;
    uint32_t growth;
    growthrule_rule rule;
    growthrule_waits rows[ROWS];
    growthrule_waits waiting;
    uint64_t asked_ms;
    uint64_t started_ms;
    uint32_t figures[GROWTHRULE_KIT_HOURS];
} fuzz_input;

static fuzz_input g_input;
static uint8_t g_bytes[sizeof(fuzz_input)];
static growthrule_table g_table;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void fill(const uint8_t *data, size_t size) {
    simrng_t random;
    uint64_t seed = size;
    for (size_t index = 0; index < size; index++) seed = seed * 31 + data[index];
    simrng_seed(&random, seed);
    for (size_t index = 0; index < sizeof g_bytes; index++) g_bytes[index] = (uint8_t)simrng_below(&random, UINT8_MAX + 1u);
    if (size != 0) memcpy(g_bytes, data, size < sizeof g_bytes ? size : sizeof g_bytes);
    memcpy(&g_input, g_bytes, sizeof g_input);
}

static void bring_near(growthrule_waits *row) {
    row->jobs %= 30;
    row->wait_ms = row->jobs * (row->wait_ms % NEAR_MS);
    for (uint32_t index = 0; index < GROWTHRULE_DIMENSIONS; index++) row->held_ms[index] %= HELD_BY;
}

static void prepare_rule(void) {
    g_input.rule.minutes %= ROWS + 1;
    if ((g_input.flags & NEAR) != 0) {
        g_input.rule.short_ms %= NEAR_MS;
        g_input.rule.enough_ms %= NEAR_MS;
        g_input.rule.least_jobs %= NEAR_JOBS;
    }
    if ((g_input.flags & USUAL) == 0) return;
    g_input.rule = growthrule_usual();
    g_input.rule.minutes = ROWS;
}

static void prepare_hour(void) {
    prepare_rule();
    if ((g_input.flags & NEAR) == 0) return;
    for (uint32_t index = 0; index < ROWS; index++) bring_near(&g_input.rows[index]);
    bring_near(&g_input.waiting);
}

static void check_now(uint32_t count, growthrule_verdict before) {
    growthrule_hour hour = {g_input.rows, count, g_input.booked_milli, g_input.waiting};
    growthrule_now now = growthrule_now_of(&g_input.rule, &hour, before);
    growthrule_now plain = growthrule_kit_plain_now(&g_input.rule, &hour, before);
    growthrule_job job = {.asked_ms = g_input.asked_ms, .started_ms = g_input.started_ms, .held_ms = {1, 2, 3, 4}};
    require(growthrule_kit_same_now(&now, &plain));
    require(now.verdict == GROWTHRULE_NO_STATEMENT || now.verdict == GROWTHRULE_ENOUGH || now.verdict == GROWTHRULE_SHORT);
    growthrule_add_job(&hour.waiting, &job, UINT64_MAX);
    now = growthrule_now_of(&g_input.rule, &hour, before);
    require(growthrule_kit_same_now(&now, &plain));
}

static void check_each_now(void) {
    static const growthrule_verdict words[] = {GROWTHRULE_NO_STATEMENT, GROWTHRULE_ENOUGH, GROWTHRULE_SHORT, GROWTHRULE_FULL_SOON};
    for (uint32_t count = 0; count <= ROWS; count++) {
        for (uint32_t index = 0; index < VERDICTS; index++) check_now(count, words[index]);
    }
}

static uint32_t figure_of(uint32_t hour) {
    uint32_t drawn = g_input.figures[hour];
    if (drawn % PARTS < g_input.unknown % PARTS) return GROWTHRULE_UNKNOWN;
    if ((g_input.flags & NEAR) == 0) return drawn / PARTS % (MOST_BOOKED + 1);
    return drawn / PARTS % NEAR_BOOKED + hour / DAY * (g_input.growth % NEAR_GROWTH);
}

static void check_ahead(void) {
    uint32_t full_milli = g_input.booked_milli % ((g_input.flags & NEAR) != 0 ? NEAR_FULL + 1 : MOST_BOOKED + 1);
    growthrule_hours hours = {growthrule_kit_figures(), g_input.count % (GROWTHRULE_KIT_HOURS + 1), full_milli};
    growthrule_ahead ahead;
    growthrule_ahead plain;
    for (uint32_t hour = 0; hour < GROWTHRULE_KIT_HOURS; hour++) growthrule_kit_figures()[hour] = figure_of(hour);
    memset(&g_table, FILLER, sizeof g_table);
    ahead = growthrule_ahead_of(&g_table, &hours);
    plain = growthrule_kit_plain_ahead(&hours);
    require(growthrule_kit_same_ahead(&ahead, &plain));
    require(ahead.verdict == GROWTHRULE_NO_STATEMENT || ahead.verdict == GROWTHRULE_ENOUGH || ahead.verdict == GROWTHRULE_FULL_SOON);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fill(data, size);
    if ((g_input.flags & AHEAD) != 0) {
        check_ahead();
        return 0;
    }
    prepare_hour();
    check_each_now();
    return 0;
}
