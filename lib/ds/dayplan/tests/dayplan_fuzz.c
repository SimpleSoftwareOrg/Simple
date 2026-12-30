#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/dayplan/tests/dayplan_kit.h"

enum { HEAD = 5, STATES = 5, RAW_MARK = 128, NO_RESET = 255 };

typedef struct raw_input {
    uint64_t now_ms;
    uint64_t agent_left_ms;
    uint64_t reset_ms;
    uint32_t free_places;
    uint32_t figures[DAYPLAN_KIT_WORKS][STATES];
} raw_input;

static dayplan_work g_works[DAYPLAN_KIT_WORKS];
static dayplan_answer g_plain;
static raw_input g_raw;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t byte_at(const uint8_t *data, size_t size, size_t place) {
    return place < size ? data[place] : 0u;
}

static uint32_t figure(uint32_t byte) {
    return byte % 9 == 8 ? DAYPLAN_NO_FORECAST : byte % 9;
}

static dayplan_state state_of(uint32_t figure_of_state) {
    static const dayplan_state states[STATES] = {DAYPLAN_WAITING, DAYPLAN_WAITING, DAYPLAN_WAITING, DAYPLAN_RUNNING, DAYPLAN_FOR_PERSON};
    return states[figure_of_state % STATES];
}

static void check_small(const uint8_t *data, size_t size) {
    dayplan_question question = {.works = g_works, .count = byte_at(data, size, 0) % (DAYPLAN_KIT_WORKS + 1)};
    uint32_t reset = byte_at(data, size, 4);
    question.free_places = byte_at(data, size, 1) % 4;
    question.now_ms = byte_at(data, size, 2) % 20;
    question.agent_left_ms = byte_at(data, size, 3) % 40;
    question.reset_ms = reset == NO_RESET ? DAYPLAN_NO_TIME : reset % 60;
    for (uint32_t index = 0; index < question.count; index++) {
        size_t place = HEAD + (size_t)index * STATES;
        g_works[index].state = state_of(byte_at(data, size, place));
        g_works[index].runs_left = byte_at(data, size, place + 1) % 4;
        g_works[index].run_ms = figure(byte_at(data, size, place + 2));
        g_works[index].agent_ms = figure(byte_at(data, size, place + 3));
        g_works[index].ran_ms = byte_at(data, size, place + 4) % 10;
    }
    dayplan_kit_plain(&question, &g_plain);
    require(dayplan_kit_equal_rows(dayplan_kit_ask(&question), g_plain.rows, g_plain.count) == g_plain.count);
}

static void check_rows(const dayplan_question *question) {
    const dayplan_answer *answer = dayplan_kit_ask(question);
    uint32_t seen = 0;
    bool person = false;
    require(answer != NULL && answer->count == (question->count < DAYPLAN_ROWS ? question->count : DAYPLAN_ROWS));
    for (uint32_t place = 0; place < answer->count; place++) {
        const dayplan_row *row = &answer->rows[place];
        uint32_t mark = 1u << row->work;
        require(row->start_ms <= row->end_ms);
        require((seen & mark) == 0);
        require(!person || row->held_by == DAYPLAN_PERSON);
        person = row->held_by == DAYPLAN_PERSON;
        seen |= mark;
    }
}

static void check_raw(const uint8_t *data, size_t size) {
    dayplan_question question = {.works = g_works, .count = DAYPLAN_KIT_WORKS};
    memset(&g_raw, 0, sizeof g_raw);
    memcpy(&g_raw, data, size < sizeof g_raw ? size : sizeof g_raw);
    question.free_places = g_raw.free_places;
    question.now_ms = g_raw.now_ms;
    question.agent_left_ms = g_raw.agent_left_ms;
    question.reset_ms = g_raw.reset_ms;
    for (uint32_t index = 0; index < DAYPLAN_KIT_WORKS; index++) {
        const uint32_t *figures = g_raw.figures[index];
        g_works[index] = (dayplan_work){state_of(figures[0]), figures[1], figures[2], figures[3], figures[4]};
    }
    check_rows(&question);
    question.free_places ^= 1u;
    check_rows(&question);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    check_small(data, size);
    if (byte_at(data, size, 0) >= RAW_MARK) check_raw(data + 1, size - 1);
    return 0;
}
