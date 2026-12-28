#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/press/tests/press_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { PRESS_FUZZ_MAX_NUMBERS = 96 };

typedef struct press_fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t pos;
} press_fuzz_reader;

typedef struct press_fuzz_model {
    uint64_t conn[PRESS_FUZZ_MAX_NUMBERS];
    uint8_t called[PRESS_FUZZ_MAX_NUMBERS];
    uint8_t outcome[PRESS_FUZZ_MAX_NUMBERS];
    uint8_t active[PRESS_FUZZ_MAX_NUMBERS];
} press_fuzz_model;

static press_settings press_fuzz_settings;
static press_fuzz_model press_fuzz_state;
static unsigned char press_fuzz_tail[4097];
static uint32_t press_fuzz_counter;
static uint64_t press_fuzz_starts;

static void press_fuzz_must(bool holds) {
    if (!holds) abort();
}

static uint8_t press_fuzz_byte(press_fuzz_reader *reader) {
    if (reader->pos >= reader->size) return 0;
    return reader->data[reader->pos++];
}

static void press_fuzz_check_answers(void) {
    uint32_t count = press_bench_count_kind(PRESS_BENCH_ANSWERED);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        press_answered answer;
        uint32_t num;
        press_fuzz_must(press_bench_get_output(PRESS_BENCH_ANSWERED, index, &head, &payload));
        memcpy(&answer, payload, sizeof answer);
        num = answer.number[0];
        if (num == 0u || num >= PRESS_FUZZ_MAX_NUMBERS) continue;
        press_fuzz_must(press_fuzz_state.outcome[num] == 0u);
        press_fuzz_state.outcome[num] = answer.outcome;
    }
}

static void press_fuzz_step_asked(press_fuzz_reader *reader) {
    uint32_t num = 1u + (uint32_t)(press_fuzz_byte(reader) % (PRESS_FUZZ_MAX_NUMBERS - 1u));
    uint8_t flags = press_fuzz_byte(reader);
    uint32_t tail_bytes = (flags & 1u) != 0u ? (uint32_t)(press_fuzz_byte(reader) % 32u) : 0u;
    uint32_t counter = ++press_fuzz_counter;
    uint64_t starts = press_fuzz_starts;
    press_asked event = press_bench_asked(num, starts, counter, 1u + (uint32_t)(flags & 3u));
    if ((flags & 4u) != 0u) event.action = PRESS_BENCH_ACT_READ;
    if ((flags & 8u) != 0u) event.kind = PRESS_KIND_AT_ONCE;
    if ((flags & 16u) != 0u) event.family = 99;
    event.args_bytes = tail_bytes;
    if (tail_bytes > 0u) memset(press_fuzz_tail, (int)flags, tail_bytes);
    press_fuzz_must(press_bench_send_asked(&event, press_fuzz_tail, tail_bytes, false) == EVTEST_OK);
    if (press_bench_count_kind(PRESS_BENCH_REQUEST_1) > 0u) {
        press_fuzz_must(press_bench_count_kind(PRESS_BENCH_REQUEST_1) == 1u);
        press_fuzz_must(press_fuzz_state.called[num] == 0u);
        press_fuzz_state.called[num] = 1u;
        press_fuzz_state.conn[num] = event.conn;
        press_fuzz_state.active[num] = 1u;
    }
    press_fuzz_check_answers();
}

static void press_fuzz_refusal(press_fuzz_reader *reader, uint64_t conn) {
    static char words[512];
    uint32_t length = 1u + (uint32_t)press_fuzz_byte(reader) % 250u;
    for (uint32_t index = 0; index + 2u <= length; index += 2u) memcpy(words + index, "\xc3\xa9", 2);
    words[length & ~1u] = (press_fuzz_byte(reader) & 1u) != 0u ? 'a' : '\0';
    words[(length & ~1u) + 1u] = '\0';
    if (words[0] == '\0') words[0] = 'a';
    if (words[0] == 'a') words[1] = '\0';
    press_fuzz_must(press_bench_send_refusal(conn, words) == EVTEST_OK);
}

static void press_fuzz_step_reply(press_fuzz_reader *reader) {
    uint32_t num = 1u + (uint32_t)(press_fuzz_byte(reader) % (PRESS_FUZZ_MAX_NUMBERS - 1u));
    uint8_t is_error = press_fuzz_byte(reader) & 1u;
    uint64_t conn = press_fuzz_state.conn[num] != 0u ? press_fuzz_state.conn[num] : press_bench_conn(1, num);
    if (is_error != 0u) press_fuzz_refusal(reader, conn);
    else press_fuzz_must(press_bench_send_reply(conn, 0, false) == EVTEST_OK);
    press_fuzz_check_answers();
}

static void press_fuzz_step_waits(press_fuzz_reader *reader) {
    uint32_t num = 1u + (uint32_t)(press_fuzz_byte(reader) % (PRESS_FUZZ_MAX_NUMBERS - 1u));
    press_answered waits;
    if (press_fuzz_state.conn[num] == 0u || press_fuzz_state.outcome[num] != 0u) return;
    memset(&waits, 0, sizeof waits);
    press_bench_number(waits.number, num);
    waits.conn = press_fuzz_state.conn[num];
    waits.outcome = 4;
    press_fuzz_must(press_bench_fold_answered(&waits) == EVTEST_OK);
    press_fuzz_state.outcome[num] = 4;
}

static void press_fuzz_step_action(press_fuzz_reader *reader, uint8_t kind) {
    if (kind == 0u) press_fuzz_step_asked(reader);
    else if (kind == 1u) press_fuzz_step_reply(reader);
    else if (kind == 2u) {
        press_fuzz_must(press_bench_tick(press_fuzz_byte(reader) % 70u) == EVTEST_OK);
        press_fuzz_check_answers();
    } else if (kind == 3u) {
        press_fuzz_starts++;
        press_fuzz_must(press_bench_start(press_fuzz_starts) == EVTEST_OK);
        press_fuzz_check_answers();
    } else {
        press_fuzz_step_waits(reader);
    }
    press_fuzz_must(press_bench_book()->open_count <= 64u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    press_fuzz_reader reader = {.data = data, .size = size, .pos = 0};
    uint32_t steps;
    press_bench_default_settings(&press_fuzz_settings);
    press_fuzz_must(press_bench_open(&press_fuzz_settings));
    memset(&press_fuzz_state, 0, sizeof press_fuzz_state);
    press_fuzz_counter = 0;
    press_fuzz_starts = 1;
    steps = size < 32 ? (uint32_t)size : 32u;
    for (uint32_t index = 0; index < steps; index++) press_fuzz_step_action(&reader, press_fuzz_byte(&reader) % 5u);
    press_fuzz_must(press_bench_book()->open_count <= 64u);
    return 0;
}
