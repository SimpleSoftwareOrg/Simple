#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/edge/runmeter/tests/runmeter_kit.h"

enum { FUZZ_HEAD = 2, FUZZ_TEXT = 8192, FUZZ_ROOM = 1 << 20, FUZZ_PIECES = 16 };

typedef struct fuzz_state {
    uint64_t expected;
    uint64_t sum;
    bool all_told;
    bool saw_whole;
    uint64_t whole;
} fuzz_state;

static const char *const fuzz_parts[] = {
    "{", "}", "[", "]", ",", ":", "\n", "\"event\":\"init\",", "\"event\":\"step_update\",", "\"type\":\"step_finish\",",
    "\"type\":\"result\",", "\"init\":{\"model\":\"model-g\"}", "\"step_update\":{", "\"state\":\"DONE\",",
    "\"state\":\"ACTIVE\",", "\"step_index\":0,", "\"step_index\":1,", "\"step_index\":2,", "\"step_index\":0.5,",
    "\"usage\":{", "\"input_tokens\":70,", "\"cache_read_tokens\":500,", "\"output_tokens\":90,", "\"part\":{",
    "\"cost\":0.5,", "\"cost\":0.25,", "\"cost\":0,", "\"cost\":-1,", "\"tokens\":{", "\"input\":70,", "\"output\":90,",
    "\"reasoning\":25,", "\"cache\":{\"read\":500,\"write\":0},", "\"total_cost_usd\":0.0234567",
    "\"total_cost_usd\":0", "\"total_cost_usd\":1e-7", "null", "}}", "}\n", "\\u00",
};

static char fuzz_text[FUZZ_TEXT];
static char fuzz_whole[FUZZ_ROOM];
static char fuzz_split[FUZZ_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static core_str_t fuzz_build(core_str_t bytes) {
    core_buf_t into;
    fuzz_require(core_buf_init(&into, fuzz_text, sizeof fuzz_text));
    for (size_t place = 0u; place < bytes.len && !core_buf_overflow(&into); place++) {
        size_t part = (size_t)(uint8_t)bytes.ptr[place] % (sizeof fuzz_parts / sizeof fuzz_parts[0]);
        core_buf_put_str(&into, core_str_from_cstr(fuzz_parts[part]));
    }
    return core_buf_str(&into);
}

static void fuzz_check_amount(fuzz_state *state, const runmeter_amount *amount) {
    fuzz_require(amount->amount < (uint64_t)INT64_MAX);
    if (amount->answer == (uint64_t)INT64_MAX) {
        state->saw_whole = true;
        state->whole = amount->amount;
        return;
    }
    fuzz_require(amount->answer == state->expected);
    state->expected++;
    if (amount->basis == RUNMETER_TOLD) {
        state->sum += amount->amount;
    } else {
        state->all_told = false;
    }
}

static void fuzz_drain(core_buf_t *said, fuzz_state *state, core_str_t text, size_t piece) {
    runmeter_amount amount;
    for (size_t used = 0u; used < text.len; used += piece) {
        size_t left = text.len - used;
        core_str_t rest = {text.ptr + used, left < piece ? left : piece};
        while (runmeter_feed(&runmeter_kit_meter, &rest, &amount)) {
            fuzz_check_amount(state, &amount);
            runmeter_kit_write_amount(said, &amount);
        }
        fuzz_require(rest.len == 0u);
    }
}

static void fuzz_read(core_buf_t *said, uint32_t row_index, core_str_t text, size_t piece) {
    runmeter_run run = runmeter_kit_run(row_index, "model-g", true, (runmeter_past){0, 0});
    fuzz_state state = {1u, 0u, true, false, 0u};
    runmeter_amount amount;
    fuzz_require(runmeter_begin(&runmeter_kit_meter, &run));
    fuzz_drain(said, &state, text, piece);
    for (;;) {
        runmeter_end ended = runmeter_finish(&runmeter_kit_meter, &amount);
        if (ended == RUNMETER_ANSWER) {
            fuzz_check_amount(&state, &amount);
            runmeter_kit_write_amount(said, &amount);
        } else if (ended == RUNMETER_WHOLE) {
            fuzz_check_amount(&state, &amount);
            runmeter_kit_write_amount(said, &amount);
            break;
        } else {
            break;
        }
    }
    if (row_index == RUNMETER_KIT_OPENCODE && state.saw_whole) {
        fuzz_require(state.all_told && state.whole == state.sum);
    }
    fuzz_require(!core_buf_overflow(said));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t whole;
    core_buf_t split;
    core_str_t text;
    uint32_t row_index;
    uint64_t broken;
    uint64_t unknown;
    if (size < FUZZ_HEAD || size > FUZZ_TEXT) return 0;
    row_index = data[0] % 3u;
    text = fuzz_build((core_str_t){(const char *)data + FUZZ_HEAD, size - FUZZ_HEAD});
    fuzz_require(core_buf_init(&whole, fuzz_whole, sizeof fuzz_whole));
    fuzz_require(core_buf_init(&split, fuzz_split, sizeof fuzz_split));
    fuzz_read(&whole, row_index, text, FUZZ_ROOM);
    broken = runmeter_kit_meter.broken;
    unknown = runmeter_kit_meter.unknown;
    fuzz_read(&split, row_index, text, 1u + data[1] % FUZZ_PIECES);
    fuzz_require(runmeter_kit_meter.broken == broken);
    fuzz_require(runmeter_kit_meter.unknown == unknown);
    fuzz_require(core_str_eq(core_buf_str(&whole), core_buf_str(&split)));
    return 0;
}
