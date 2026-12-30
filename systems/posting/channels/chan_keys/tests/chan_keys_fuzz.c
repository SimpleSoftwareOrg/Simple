#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/channels/chan_keys/tests/chan_keys_bench.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"

enum { KEYS_FUZZ_ARGS = 128, KEYS_FUZZ_STEPS = 24 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static chan_keys_bench fuzz_bench;
static bool fuzz_ready;

static void chan_keys_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void chan_keys_fuzz_check_rows(void) {
    const chan_keys_state *state = chan_keys_bench_state();
    chan_keys_fuzz_require(chan_keys_page_of(state).len <= 256u);
    for (uint32_t number = 1u; number <= 32u; number++) {
        const chan_keys_row *row = chan_keys_row_of(state, number);
        chan_keys_fuzz_require(row->is_set <= 1u && row->missing <= 1u && row->is_set + row->missing <= 1u);
        if (number > POSTING_KEYS_ROWS) chan_keys_fuzz_require(row->action == 0u && row->change == 0u);
        if (row->missing != 0u) chan_keys_fuzz_require(row->change == 0u);
    }
}

static channels_key_changed chan_keys_fuzz_event(const uint8_t *data) {
    channels_key_changed event;
    memcpy(&event, data, sizeof event);
    event.key = (uint8_t)(event.key % (POSTING_KEYS_ROWS + 2u));
    event.action = (uint8_t)(event.action % 8u);
    event.is_set &= 1u;
    event.has_previous &= 1u;
    memset(event.reserved, 0, sizeof event.reserved);
    if (event.is_set == 0u) memset(event.fingerprint, 0, sizeof event.fingerprint);
    if (event.action == CHANNELS_KEY_MISSING_AT_START) event.change = 0u;
    if (event.action == CHANNELS_KEY_MISSING_AT_START || event.action == CHANNELS_KEY_RENEWED) event.person = 0u;
    return event;
}

static void chan_keys_fuzz_check_change(const channels_key_changed *event, const chan_keys_row *before) {
    const chan_keys_row *row = chan_keys_row_of(chan_keys_bench_state(), event->key);
    bool newer = event->change >= before->change || event->at_utc > before->at_utc;
    if (!channels_key_changed_valid(event)) {
        chan_keys_fuzz_require(memcmp(row, before, sizeof *row) == 0);
    } else if (event->key <= POSTING_KEYS_ROWS && newer) {
        chan_keys_fuzz_require(row->change == event->change);
    }
}

static void chan_keys_fuzz_push(const uint8_t *data) {
    channels_key_changed event = chan_keys_fuzz_event(data);
    const chan_keys_row *row = chan_keys_row_of(chan_keys_bench_state(), event.key);
    chan_keys_row before = {0};
    evtest_rc pushed;
    if (row != NULL) before = *row;
    pushed = chan_keys_bench_push(&fuzz_bench, &event);
    chan_keys_fuzz_require(pushed != EVTEST_ARG);
    if (pushed == EVTEST_OK && row != NULL) chan_keys_fuzz_check_change(&event, &before);
}

static void chan_keys_fuzz_ask(const uint8_t *data, size_t size) {
    char args[KEYS_FUZZ_ARGS] = "{}";
    size_t bytes = size < sizeof args - 1u ? size : sizeof args - 1u;
    chan_keys_bench_question question = {.args = args, .person = data[1] % 5u, .tool = (uint16_t)(data[2] % 6u),
                                         .caller = (uint8_t)(1u + data[3] % 3u)};
    evtest_rc asked;
    if ((data[0] & 1u) != 0u) {
        memset(args, 0, sizeof args);
        memcpy(args, data, bytes);
    }
    asked = chan_keys_bench_ask(&fuzz_bench, &question);
    chan_keys_fuzz_require(asked != EVTEST_ARG);
    if (asked != EVTEST_OK) return;
    chan_keys_fuzz_require(fuzz_bench.replies == (question.tool == 4u ? 1u : 0u));
    chan_keys_fuzz_require(fuzz_bench.audits == fuzz_bench.replies);
    if (question.person == CHAN_KEYS_BENCH_STAFF && question.tool == 4u) chan_keys_fuzz_require(fuzz_bench.is_error == 1u);
}

static void chan_keys_fuzz_page(const uint8_t *data, size_t size) {
    char address[KEYS_FUZZ_ARGS] = {0};
    size_t bytes = size < sizeof address - 1u ? size : sizeof address - 1u;
    memcpy(address, data, bytes);
    chan_keys_fuzz_require(chan_keys_bench_page(&fuzz_bench, address) != EVTEST_ARG);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t place = 0u;
    if (!fuzz_ready) {
        chan_keys_fuzz_require(chan_keys_bench_open(&fuzz_bench));
        fuzz_ready = true;
    }
    chan_keys_bench_reset(&fuzz_bench);
    chan_keys_bench_seed_people();
    for (uint32_t step = 0u; step < KEYS_FUZZ_STEPS && size - place > sizeof(channels_key_changed); step++) {
        const uint8_t *part = data + place + 1u;
        if (data[place] % 4u == 0u) chan_keys_fuzz_ask(part, size - place - 1u);
        else if (data[place] % 4u == 1u) chan_keys_fuzz_page(part, size - place - 1u);
        else chan_keys_fuzz_push(part);
        chan_keys_fuzz_check_rows();
        place += sizeof(channels_key_changed) + 1u;
    }
    return 0;
}
