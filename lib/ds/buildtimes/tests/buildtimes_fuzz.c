#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/ds/buildtimes/tests/buildtimes_kit.h"

enum { HEAD = 2, STEP = 4, LINES = 1024, FIGURES = 4, SMALL_BIT = 16, SMALL = 8, FAULT_EACH = 13, LOOK_EACH = 16 };

static buildtimes_plain g_plain;
static buildtimes_series g_series;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t number_of(uint8_t byte) {
    return byte == UINT8_MAX ? UINT32_MAX : byte;
}

static void begin(uint8_t choice, uint8_t within_ms) {
    static const buildtimes_figure figures[FIGURES] = {BUILDTIMES_WAITED, BUILDTIMES_FIRST_RED, BUILDTIMES_ENDED, BUILDTIMES_GREEN};
    buildtimes_goal goal = buildtimes_kit_goal();
    goal.figure = figures[choice % FIGURES];
    goal.targets_most = (choice & SMALL_BIT) != 0 ? SMALL : 0;
    goal.within_ms = within_ms;
    buildtimes_plain_begin(&g_plain, &goal);
    buildtimes_begin(&g_series, &goal, 1);
}

static void enter(const uint8_t bytes[STEP], uint64_t at_ms) {
    buildtimes_line line = buildtimes_kit_line(at_ms, number_of(bytes[3]));
    line.targets = number_of(bytes[0]);
    line.waited_ms = number_of(bytes[1]);
    line.first_red_ms = number_of(bytes[2]);
    line.fault = bytes[0] % FAULT_EACH == 0;
    require((buildtimes_add(&g_series, 1, &line) == 1) == buildtimes_plain_add(&g_plain, &line));
    require(g_series.within <= g_series.count && g_series.count <= BUILDTIMES_KEPT);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t lines;
    if (size < HEAD) return 0;
    lines = (size - HEAD) / STEP;
    begin(data[0], data[1]);
    for (size_t index = 0; index < lines && index < LINES; index++) {
        enter(data + HEAD + index * STEP, index + 1);
        if (index % LOOK_EACH == 0) require(buildtimes_plain_agrees(&g_plain, &g_series));
    }
    require(buildtimes_plain_agrees(&g_plain, &g_series));
    return 0;
}
