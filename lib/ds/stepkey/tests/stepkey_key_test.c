#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/stepkey/tests/stepkeykit.h"

enum { FIELDS = 21, STATES = FIELDS + 1, FIXED_BYTES = 476 };

enum { LETTERS = 8, PIECES = 6, FREE_PIECES = PIECES - 1, SPLITS = 59049, SPLITS_KEPT = 252 };

_Static_assert(sizeof(boxargs_limits) == 5u * sizeof(uint64_t), "a new limit needs a case in change_limits");
_Static_assert(sizeof(stepkey_pair) == 2u * sizeof(core_str_t), "a new field of a pair needs a case in change_texts");
_Static_assert(sizeof(stepkey_file) == sizeof(core_str_t) + sizeof(uint64_t) + sizeof(stepkey_digest),
               "a new field of a file needs a case in change_files");
_Static_assert(sizeof(stepkey_step) == 2u * sizeof(uint64_t) + 4u * (sizeof(void *) + sizeof(size_t)) +
                                           3u * sizeof(stepkey_digest) + sizeof(boxargs_limits),
               "a new field of a step needs a case in change_single, change_texts or change_files");

static stepkeykit_step g_step;
static stepkeykit_store g_store;
static stepkey_digest g_keys[SPLITS_KEPT];

static void t_the_bytes_and_the_key_are_fixed(ctest_t *test) {
    static const stepkey_digest fixed = {{
        0xe4, 0x36, 0xc7, 0xa7, 0x15, 0x2c, 0x52, 0x1c, 0xaf, 0xce, 0xdd, 0x2a, 0x11, 0xdc, 0xf5, 0x81,
        0xbc, 0x00, 0x33, 0x14, 0x54, 0xa4, 0xd8, 0x67, 0x59, 0xaf, 0x0a, 0xef, 0x12, 0xb6, 0xc1, 0xf9,
    }};
    stepkey_digest key;
    stepkeykit_compile(&g_step);
    CHECK_EQ_U64(test, stepkey_make(&g_step.step, stepkeykit_open(&g_store), &key), STEPKEY_FINE);
    CHECK_EQ_U64(test, g_store.store.bytes.len, FIXED_BYTES);
    CHECK_EQ_MEM(test, key.bytes, sizeof key.bytes, fixed.bytes, sizeof fixed.bytes);
}

static void change_limits(uint32_t field) {
    switch (field) {
        case 0: g_step.step.limits.cpu_ms++; break;
        case 1: g_step.step.limits.wall_ms++; break;
        case 2: g_step.step.limits.memory_bytes++; break;
        case 3: g_step.step.limits.processes++; break;
        default: g_step.step.limits.open_files++; break;
    }
}

static void change_texts(uint32_t field) {
    switch (field) {
        case 5: g_step.arguments[1] = core_str_from_cstr("-d"); break;
        case 6: g_step.step.argument_count--; break;
        case 7: g_step.environment[0].name = core_str_from_cstr("HOMES"); break;
        case 8: g_step.environment[1].value = core_str_from_cstr("C"); break;
        case 9: g_step.step.environment_count--; break;
        case 10: g_step.outputs[1] = core_str_from_cstr("out/b.o"); break;
        default: g_step.step.output_count--; break;
    }
}

static void change_files(uint32_t field) {
    switch (field) {
        case 12: g_step.inputs[2].path = core_str_from_cstr("tools/make"); break;
        case 13: g_step.inputs[1].mode = TREEROWS_EXECUTABLE; break;
        case 14: g_step.inputs[1].digest.bytes[STEPKEY_DIGEST_BYTES - 1]++; break;
        default: g_step.step.input_count--; break;
    }
}

static void change_single(uint32_t field) {
    switch (field) {
        case 16: g_step.step.form++; break;
        case 17: g_step.step.kind++; break;
        case 18: g_step.step.box.bytes[0]++; break;
        case 19: g_step.step.filter.bytes[0]++; break;
        default: g_step.step.tools.bytes[0]++; break;
    }
}

static void change(uint32_t field) {
    if (field < 5) {
        change_limits(field);
    } else if (field < 12) {
        change_texts(field);
    } else if (field < 16) {
        change_files(field);
    } else {
        change_single(field);
    }
}

static bool known(uint32_t count, const stepkey_digest *key) {
    for (uint32_t before = 0; before < count; before++) {
        if (stepkeykit_same_digest(&g_keys[before], key)) return true;
    }
    return false;
}

static void t_every_field_changes_the_key(ctest_t *test) {
    for (uint32_t state = 0; state < STATES; state++) {
        stepkeykit_compile(&g_step);
        if (state != 0) change(state - 1u);
        g_keys[state] = stepkeykit_key(&g_step.step);
        CHECK(test, !known(state, &g_keys[state]));
        CHECK_EQ_U64(test, stepkeykit_no_digest(&g_keys[state]), g_step.step.form != STEPKEY_FORM);
    }
}

static core_str_t piece(const char **from, size_t length) {
    core_str_t text = {*from, length};
    *from += length;
    return text;
}

static bool split(uint32_t number) {
    const char *from = "aaaaaaaa";
    size_t lengths[PIECES];
    size_t left = LETTERS;
    for (uint32_t index = 0; index < FREE_PIECES; index++) {
        lengths[index] = number % (LETTERS + 1u);
        number /= LETTERS + 1u;
        if (lengths[index] > left) return false;
        left -= lengths[index];
    }
    lengths[FREE_PIECES] = left;
    if (lengths[2] == 0 || lengths[4] == 0 || lengths[5] == 0) return false;
    g_step.arguments[0] = piece(&from, lengths[0]);
    g_step.arguments[1] = piece(&from, lengths[1]);
    g_step.environment[0].name = piece(&from, lengths[2]);
    g_step.environment[0].value = piece(&from, lengths[3]);
    g_step.inputs[0].path = piece(&from, lengths[4]);
    g_step.outputs[0] = piece(&from, lengths[5]);
    return true;
}

static void t_two_different_steps_never_share_bytes(ctest_t *test) {
    uint32_t count = 0;
    stepkeykit_compile(&g_step);
    g_step.step.argument_count = 2;
    g_step.step.environment_count = 1;
    g_step.step.input_count = 1;
    g_step.step.output_count = 1;
    for (uint32_t number = 0; number < SPLITS; number++) {
        stepkey_digest key;
        if (!split(number)) continue;
        key = stepkeykit_key(&g_step.step);
        CHECK(test, !stepkeykit_no_digest(&key) && !known(count, &key));
        g_keys[count] = key;
        count++;
    }
    CHECK_EQ_U64(test, count, SPLITS_KEPT);
}

static void t_a_text_does_not_move_into_the_next_list(ctest_t *test) {
    stepkeykit_compile(&g_step);
    g_step.step.environment_count = 0;
    g_keys[0] = stepkeykit_key(&g_step.step);
    g_step.environment[0] = (stepkey_pair){g_step.arguments[1], g_step.arguments[2]};
    g_step.step.argument_count = 1;
    g_step.step.environment_count = 1;
    g_keys[1] = stepkeykit_key(&g_step.step);
    CHECK(test, !stepkeykit_no_digest(&g_keys[0]) && !stepkeykit_no_digest(&g_keys[1]));
    CHECK(test, !stepkeykit_same_digest(&g_keys[0], &g_keys[1]));
}

CTEST_SUITE("stepkey_key", {"the_bytes_and_the_key_are_fixed", t_the_bytes_and_the_key_are_fixed},
            {"every_field_changes_the_key", t_every_field_changes_the_key},
            {"two_different_steps_never_share_bytes", t_two_different_steps_never_share_bytes},
            {"a_text_does_not_move_into_the_next_list", t_a_text_does_not_move_into_the_next_list})
