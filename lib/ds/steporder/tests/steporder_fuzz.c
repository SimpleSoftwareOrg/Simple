#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/ds/steporder/tests/steporder_kit.h"
#include "lib/ds/steporder/tests/steporder_plain.h"

enum { HEAD = 2, STEP_BYTES = 3, NUMBERS = 32, NO_NUMBER = 31, BACKWARD = 128 };

typedef struct fuzz_play {
    steporder_kit_row rows[STEPORDER_KIT_SHOWN];
    steporder order;
    steporder_plain plain;
    uint32_t running[STEPORDER_KIT_SHOWN];
    uint32_t running_count;
} fuzz_play;

static fuzz_play g_play;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void add_before(uint32_t step, uint8_t byte) {
    steporder_kit_row *row = &g_play.rows[step];
    uint32_t before = byte % NUMBERS;
    if (byte >= BACKWARD) before = step == 0 ? NO_NUMBER : byte % step;
    if (before != NO_NUMBER) row->befores[row->before_count++] = before;
}

static void read_step(uint32_t step, const uint8_t bytes[STEP_BYTES]) {
    steporder_kit_row *row = &g_play.rows[step];
    *row = (steporder_kit_row){.expected_ms = bytes[0] / 16u, .changed = (bytes[0] & 1u) != 0, .first = (bytes[0] & 2u) != 0};
    row->earlier = bytes[0] / 4 % 4;
    add_before(step, bytes[1]);
    add_before(step, bytes[2]);
}

static bool begin(uint32_t count, uint8_t flags) {
    steporder_rule rule = {.places = 1u + flags % 4u, .stop_at_red = flags >= BACKWARD};
    steporder_begun begun = steporder_kit_begin(&g_play.order, g_play.rows, count, &rule);
    steporder_begun plain = steporder_plain_begin(&g_play.plain, g_play.rows, count, &rule);
    require(begun.code == plain.code && begun.step == plain.step);
    g_play.running_count = 0;
    return begun.code == STEPORDER_SORTED;
}

static steporder_word take_next(void) {
    uint32_t step = STEPORDER_STEPS;
    uint32_t plain_step = STEPORDER_STEPS;
    steporder_word word = steporder_next(&g_play.order, &step);
    require(steporder_plain_next(&g_play.plain, &plain_step) == word && step == plain_step);
    require(word != STEPORDER_WAIT || g_play.running_count > 0);
    if (word == STEPORDER_RUN) g_play.running[g_play.running_count++] = step;
    return word;
}

static void end_one(uint8_t byte) {
    static const steporder_state states[4] = {STEPORDER_RAN, STEPORDER_FOUND, STEPORDER_RED, STEPORDER_NOT_RUN};
    uint32_t place = byte / 64u % g_play.running_count;
    uint32_t step = g_play.running[place];
    steporder_state state = states[byte / 4 % 4];
    uint8_t digest = byte / 16 % 4;
    g_play.running[place] = g_play.running[--g_play.running_count];
    require(steporder_kit_end(&g_play.order, step, state, digest));
    require(!steporder_kit_end(&g_play.order, step, state, digest));
    steporder_plain_end(&g_play.plain, step, state, digest);
}

static void say_word(uint8_t byte) {
    if (byte == UINT8_MAX) {
        steporder_stop(&g_play.order);
        steporder_plain_stop(&g_play.plain);
    } else if (byte % 2 == 0 || g_play.running_count == 0) {
        take_next();
    } else {
        end_one(byte);
    }
    require(steporder_plain_agrees(&g_play.plain, &g_play.order));
}

static void finish(void) {
    steporder_word word = take_next();
    while (word != STEPORDER_OVER) {
        if (word == STEPORDER_WAIT) end_one(0);
        require(steporder_plain_agrees(&g_play.plain, &g_play.order));
        word = take_next();
    }
    require(g_play.running_count == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t count;
    size_t start = HEAD;
    if (size < HEAD) return 0;
    count = data[0] % (STEPORDER_KIT_SHOWN + 1u);
    if (size - HEAD < (size_t)count * STEP_BYTES) return 0;
    for (uint32_t step = 0; step < count; step++, start += STEP_BYTES) read_step(step, data + start);
    if (!begin(count, data[1])) return 0;
    for (size_t place = start; place < size; place++) say_word(data[place]);
    finish();
    return 0;
}
