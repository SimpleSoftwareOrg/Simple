#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/idlerule/idlerule.h"

enum { THREAD = 1000, QUARTER_THREAD = 250, ONE_IN_FOUR = 4, ONE_IN_SIXTEEN = 16 };

typedef struct small_input {
    uint8_t kept_processor;
    uint8_t kept_memory;
    uint8_t piece;
    uint8_t highest_heat;
    uint8_t highest_wait;
    uint8_t most;
    uint8_t off;
    uint8_t free_processor;
    uint8_t free_memory;
    uint8_t processor_wait;
    uint8_t memory_wait;
    uint8_t heat;
    uint8_t needed;
    uint8_t waits;
    uint8_t running;
} small_input;

typedef struct wide_input {
    int64_t settings[5];
    int64_t now[6];
    uint32_t most;
    uint32_t running;
    uint8_t on;
    uint8_t waits;
    uint8_t known;
} wide_input;

typedef struct fuzz_case {
    idlerule_settings settings;
    idlerule_now now;
    uint32_t running;
} fuzz_case;

static small_input g_small;
static wide_input g_wide;
static fuzz_case g_case;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static int64_t figure_of(uint8_t byte, uint32_t count) {
    return (int64_t)(byte % count) - 1;
}

static int64_t threads_of(uint8_t byte, uint32_t count) {
    int64_t figure = figure_of(byte, count);
    return figure < 0 ? figure : figure * QUARTER_THREAD;
}

static fuzz_case small_case(void) {
    return (fuzz_case){
        .settings = {.kept_processor_milli = threads_of(g_small.kept_processor, 9),
                     .kept_memory_kib = figure_of(g_small.kept_memory, 20),
                     .piece_memory_kib = g_small.piece % 6,
                     .highest_heat = figure_of(g_small.highest_heat, 6),
                     .highest_wait_milli = figure_of(g_small.highest_wait, 6),
                     .most_pieces = g_small.most % 40,
                     .on = g_small.off % ONE_IN_SIXTEEN != 1},
        .now = {.free_processor_milli = threads_of(g_small.free_processor, 61),
                .free_memory_kib = figure_of(g_small.free_memory, 80),
                .processor_wait_milli = figure_of(g_small.processor_wait, 5),
                .memory_wait_milli = figure_of(g_small.memory_wait, 5),
                .heat = figure_of(g_small.heat, 5),
                .work_memory_kib = figure_of(g_small.needed, 31),
                .work_waits = g_small.waits % ONE_IN_FOUR == 1},
        .running = g_small.running % 40,
    };
}

static void calm_down(fuzz_case *one) {
    one->settings.highest_heat = 5;
    one->settings.highest_wait_milli = 5;
    one->now.heat = 0;
    one->now.processor_wait_milli = 0;
    one->now.memory_wait_milli = 0;
    one->now.free_memory_kib = 78;
    one->now.free_processor_milli = 59 * QUARTER_THREAD;
}

static bool plain_fit(const idlerule_settings *settings) {
    const int64_t figures[] = {settings->kept_processor_milli, settings->kept_memory_kib, settings->highest_heat, settings->highest_wait_milli,
                               settings->piece_memory_kib - 1};
    for (size_t index = 0; index < sizeof figures / sizeof figures[0]; index++) {
        if (figures[index] < 0) return false;
    }
    return settings->on;
}

static bool covered(int64_t has, int64_t wanted, int64_t given) {
    int64_t counted = has < 0 || has > wanted ? wanted : has;
    return counted + given >= wanted;
}

static bool memory_covered(uint32_t stop) {
    int64_t kept = g_case.settings.kept_memory_kib;
    int64_t needed = g_case.now.work_waits ? g_case.now.work_memory_kib : 0;
    int64_t given = stop * g_case.settings.piece_memory_kib - needed;
    return covered(g_case.now.free_memory_kib, kept, given);
}

static bool within(int64_t wait) {
    return wait >= 0 && wait <= g_case.settings.highest_wait_milli;
}

static bool limits_covered(uint32_t stop) {
    bool cool = g_case.now.heat <= g_case.settings.highest_heat;
    if (cool && within(g_case.now.processor_wait_milli) && within(g_case.now.memory_wait_milli)) return true;
    return stop >= 1 && (stop + 1) * ONE_IN_FOUR > g_case.running;
}

static bool enough(uint32_t stop) {
    if (g_case.running - stop > g_case.settings.most_pieces) return false;
    if (g_case.now.work_waits && (stop == 0 || g_case.now.work_memory_kib < 0)) return false;
    if (!covered(g_case.now.free_processor_milli, g_case.settings.kept_processor_milli, (int64_t)stop * THREAD)) return false;
    return memory_covered(stop) && limits_covered(stop);
}

static bool quiet(void) {
    int64_t highest = g_case.settings.highest_wait_milli;
    bool cool = g_case.now.heat >= 0 && g_case.now.heat < g_case.settings.highest_heat;
    return cool && g_case.now.processor_wait_milli < highest && g_case.now.memory_wait_milli < highest;
}

static bool may(uint32_t start) {
    int64_t memory = g_case.settings.kept_memory_kib + start * g_case.settings.piece_memory_kib;
    int64_t processor = g_case.settings.kept_processor_milli + (int64_t)start * THREAD;
    if (g_case.running + start > g_case.settings.most_pieces) return false;
    if (start > 1 && start * ONE_IN_FOUR > g_case.running) return false;
    return quiet() && g_case.now.free_memory_kib >= memory && g_case.now.free_processor_milli >= processor;
}

static idlerule_answer plain_next(void) {
    idlerule_answer answer = {0, 0};
    if (!plain_fit(&g_case.settings)) return (idlerule_answer){.stop = g_case.running};
    if (enough(0)) {
        while (may(answer.start + 1)) answer.start++;
        return answer;
    }
    while (answer.stop < g_case.running && (answer.stop == 0 || !enough(answer.stop))) answer.stop++;
    return answer;
}

static void check_small(bool calm) {
    idlerule_answer answer;
    idlerule_answer plain;
    g_case = small_case();
    if (calm) calm_down(&g_case);
    answer = idlerule_next(&g_case.settings, &g_case.now, g_case.running);
    plain = plain_next();
    require(answer.start == plain.start);
    require(answer.stop == plain.stop);
}

static void make_known(int64_t *figures, size_t count) {
    for (size_t index = 0; index < count; index++) figures[index] &= INT64_MAX;
}

static void check_wide(void) {
    int64_t *kept = g_wide.settings;
    int64_t *now = g_wide.now;
    idlerule_answer answer;
    if (g_wide.known % 2 == 1) {
        make_known(kept, sizeof g_wide.settings / sizeof g_wide.settings[0]);
        make_known(now, sizeof g_wide.now / sizeof g_wide.now[0]);
    }
    g_case.settings = (idlerule_settings){kept[0], kept[1], kept[2], kept[3], kept[4], g_wide.most, g_wide.on % ONE_IN_SIXTEEN != 1};
    g_case.now = (idlerule_now){now[0], now[1], now[2], now[3], now[4], now[5], g_wide.waits % ONE_IN_FOUR == 1};
    answer = idlerule_next(&g_case.settings, &g_case.now, g_wide.running);
    require(answer.stop <= g_wide.running);
    require(answer.start == 0 || answer.stop == 0);
    require(answer.start == 0 || (uint64_t)g_wide.running + answer.start <= g_wide.most);
}

static void fill(void *into, size_t room, const uint8_t *data, size_t size) {
    memset(into, 0, room);
    memcpy(into, data, size < room ? size : room);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) return 0;
    if (data[0] % 2 == 0) {
        fill(&g_small, sizeof g_small, data + 1, size - 1);
        check_small(data[0] % ONE_IN_FOUR == 0);
        return 0;
    }
    fill(&g_wide, sizeof g_wide, data + 1, size - 1);
    check_wide();
    return 0;
}
