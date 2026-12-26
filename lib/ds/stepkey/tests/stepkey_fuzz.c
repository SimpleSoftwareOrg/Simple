#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/stepkey/tests/stepkeykit.h"

enum { FUZZ_LISTS = 5, FUZZ_TEXT = 6, FUZZ_NUMBERS = 4, FUZZ_ODD = 0xF8, FUZZ_LETTERS = 256, FUZZ_STEP = 37 };

typedef struct fuzz_input {
    const uint8_t *bytes;
    size_t left;
    uint32_t behind;
    size_t letters;
} fuzz_input;

static stepkeykit_step g_step;
static stepkeykit_step g_back;
static stepkeykit_store g_store;
static stepkeykit_store g_again;
static char g_letters[FUZZ_LETTERS];
static char g_copy[STEPKEYKIT_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next(fuzz_input *input) {
    if (input->left == 0) {
        input->behind = input->behind * FUZZ_STEP + 1u;
        return (input->behind >> 8u) & UINT8_MAX;
    }
    input->bytes++;
    input->left--;
    input->behind = input->behind * FUZZ_STEP + input->bytes[-1];
    return input->bytes[-1];
}

static core_str_t next_text(fuzz_input *input, size_t least) {
    static const char letters[] = "abcdefghabcdefghabcdefghabcdef./=";
    core_str_t text = {g_letters + input->letters, least + next(input) % FUZZ_TEXT};
    for (size_t index = 0; index < text.len; index++) {
        g_letters[input->letters] = letters[next(input) % sizeof letters];
        input->letters++;
    }
    return text;
}

static uint8_t next_seldom_zero(fuzz_input *input) {
    uint8_t byte = next(input);
    return byte == 0 ? next(input) : byte;
}

static uint64_t next_number(fuzz_input *input) {
    uint8_t byte = next(input);
    return byte < FUZZ_ODD ? 1u + byte % FUZZ_NUMBERS : (uint64_t)byte << (8u * (byte % 8u));
}

static stepkey_file next_file(fuzz_input *input) {
    stepkey_file file = {.path = next_text(input, 1)};
    file.mode = next(input) < FUZZ_ODD ? TREEROWS_PLAIN + next(input) % TREEROWS_LINK : next(input) % FUZZ_LISTS;
    file.digest = stepkeykit_digest(next_seldom_zero(input));
    return file;
}

static void next_lists(fuzz_input *input) {
    g_step.step.argument_count = next(input) % FUZZ_LISTS;
    g_step.step.environment_count = next(input) % FUZZ_LISTS;
    g_step.step.input_count = next(input) % FUZZ_LISTS;
    g_step.step.output_count = next(input) % FUZZ_LISTS;
    for (size_t index = 0; index < g_step.step.argument_count; index++) g_step.arguments[index] = next_text(input, 0);
    for (size_t index = 0; index < g_step.step.environment_count; index++) {
        g_step.environment[index].name = next_text(input, 1);
        g_step.environment[index].value = next_text(input, 0);
    }
    for (size_t index = 0; index < g_step.step.input_count; index++) g_step.inputs[index] = next_file(input);
    for (size_t index = 0; index < g_step.step.output_count; index++) g_step.outputs[index] = next_text(input, 1);
}

static void next_single(fuzz_input *input) {
    g_step.step.form = STEPKEY_FORM;
    g_step.step.kind = next_number(input);
    g_step.step.box = stepkeykit_digest(next_seldom_zero(input));
    g_step.step.filter = stepkeykit_digest(next_seldom_zero(input));
    g_step.step.tools = stepkeykit_digest(next_seldom_zero(input));
    g_step.step.limits.cpu_ms = next_number(input);
    g_step.step.limits.wall_ms = next_number(input);
    g_step.step.limits.memory_bytes = next_number(input);
    g_step.step.limits.processes = next_number(input);
    g_step.step.limits.open_files = next_number(input);
}

static bool read_and_make(core_str_t bytes) {
    stepkey_digest key;
    stepkeykit_empty(&g_back);
    if (stepkey_read(bytes, &g_back.step) != STEPKEY_FINE) return false;
    require(stepkey_make(&g_back.step, stepkeykit_open(&g_again), &key) == STEPKEY_FINE);
    require(core_str_eq(g_again.store.bytes, bytes));
    return true;
}

static void change_one_byte(core_str_t bytes, size_t place, uint8_t by) {
    memcpy(g_copy, bytes.ptr, bytes.len);
    g_copy[place % bytes.len] ^= (char)(by & INT8_MAX);
    (void)read_and_make((core_str_t){g_copy, bytes.len});
    require(!read_and_make((core_str_t){bytes.ptr, place % bytes.len}));
    require(!read_and_make((core_str_t){bytes.ptr, bytes.len + 1u}));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {.bytes = data, .left = size};
    stepkey_digest key;
    size_t place = next(&input);
    uint8_t by = next(&input);
    place = place * UINT8_MAX + next(&input);
    (void)read_and_make((core_str_t){(const char *)data, size});
    stepkeykit_empty(&g_step);
    next_single(&input);
    next_lists(&input);
    stepkey_sort(&g_step.step);
    if (stepkey_make(&g_step.step, stepkeykit_open(&g_store), &key) != STEPKEY_FINE) {
        require(stepkeykit_no_digest(&key));
        return 0;
    }
    require(read_and_make(g_store.store.bytes));
    require(stepkeykit_same_step(&g_step.step, &g_back.step));
    change_one_byte(g_store.store.bytes, place, by);
    return 0;
}
