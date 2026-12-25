#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/stepkey/tests/stepkeykit.h"

enum { FORM_AT = 12, KIND_AT = 20, ARGUMENTS_AT = 28, OUTPUT_NAME_END = 21, TAIL_BYTES = 136 };

static stepkeykit_step g_step;
static stepkeykit_step g_back;
static stepkeykit_store g_store;
static stepkeykit_store g_again;
static char g_copy[STEPKEYKIT_ROOM];

static core_str_t bytes_of_compile(ctest_t *test) {
    stepkey_digest key;
    stepkeykit_compile(&g_step);
    CHECK_EQ_U64(test, stepkey_make(&g_step.step, stepkeykit_open(&g_store), &key), STEPKEY_FINE);
    memcpy(g_copy, g_store.store.bytes.ptr, g_store.store.bytes.len);
    return (core_str_t){g_copy, g_store.store.bytes.len};
}

static stepkey_refusal read_back(core_str_t bytes) {
    stepkeykit_empty(&g_back);
    return stepkey_read(bytes, &g_back.step);
}

static bool nothing_read(void) {
    static const stepkey_step nothing;
    return g_back.step.arguments == NULL && g_back.step.inputs == NULL && stepkeykit_same_step(&g_back.step, &nothing);
}

static void t_reading_back_gives_the_same_step(ctest_t *test) {
    core_str_t bytes = bytes_of_compile(test);
    stepkey_digest first = stepkeykit_key(&g_step.step);
    stepkey_digest second;
    CHECK_EQ_U64(test, read_back(bytes), STEPKEY_FINE);
    CHECK(test, stepkeykit_same_step(&g_step.step, &g_back.step));
    second = stepkeykit_key(&g_back.step);
    CHECK(test, stepkeykit_same_digest(&first, &second));
}

static void t_a_step_with_empty_lists_comes_back(ctest_t *test) {
    stepkey_digest key;
    stepkeykit_compile(&g_step);
    g_step.step.argument_count = 0;
    g_step.step.environment_count = 0;
    g_step.step.input_count = 0;
    g_step.step.output_count = 0;
    CHECK_EQ_U64(test, stepkey_make(&g_step.step, stepkeykit_open(&g_store), &key), STEPKEY_FINE);
    CHECK_EQ_U64(test, read_back(g_store.store.bytes), STEPKEY_FINE);
    CHECK(test, stepkeykit_same_step(&g_step.step, &g_back.step));
}

static void t_bytes_that_were_cut_or_grew_are_refused(ctest_t *test) {
    core_str_t bytes = bytes_of_compile(test);
    for (size_t length = 0; length < bytes.len; length++) {
        CHECK_EQ_U64(test, read_back((core_str_t){bytes.ptr, length}), STEPKEY_BROKEN);
        CHECK(test, nothing_read());
    }
    g_copy[bytes.len] = '\0';
    CHECK_EQ_U64(test, read_back((core_str_t){bytes.ptr, bytes.len + 1u}), STEPKEY_BROKEN);
    CHECK(test, nothing_read());
}

static void t_a_changed_byte_is_refused_or_another_step(ctest_t *test) {
    core_str_t bytes = bytes_of_compile(test);
    uint32_t read = 0;
    for (size_t index = 0; index < bytes.len; index++) {
        stepkey_digest key;
        g_copy[index] ^= 1;
        if (read_back(bytes) == STEPKEY_FINE) {
            read++;
            CHECK(test, !stepkeykit_same_step(&g_step.step, &g_back.step));
            CHECK_EQ_U64(test, stepkey_make(&g_back.step, stepkeykit_open(&g_again), &key), STEPKEY_FINE);
            CHECK(test, core_str_eq(g_again.store.bytes, bytes));
        }
        g_copy[index] ^= 1;
    }
    CHECK(test, read > bytes.len / 2u);
}

static void t_another_form_is_refused(ctest_t *test) {
    core_str_t bytes = bytes_of_compile(test);
    g_copy[FORM_AT] = STEPKEY_FORM + 1;
    CHECK_EQ_U64(test, read_back(bytes), STEPKEY_OTHER_FORM);
    CHECK(test, nothing_read());
    CHECK_EQ_U64(test, read_back((core_str_t){bytes.ptr, KIND_AT}), STEPKEY_OTHER_FORM);
}

static void t_a_result_is_no_step(ctest_t *test) {
    stepkey_result result = {.texts = stepkeykit_digest(1)};
    stepkey_digest digest;
    CHECK_EQ_U64(test, stepkey_result_digest(&result, stepkeykit_open(&g_store), &digest), STEPKEY_FINE);
    CHECK_EQ_U64(test, read_back(g_store.store.bytes), STEPKEY_BROKEN);
}

static stepkey_refusal read_with_less_room(core_str_t bytes, size_t less) {
    stepkeykit_empty(&g_back);
    g_back.step.argument_count = 3u - (less == 1u);
    g_back.step.environment_count = 2u - (less == 2u);
    g_back.step.input_count = 3u - (less == 3u);
    g_back.step.output_count = 2u - (less == 4u);
    return stepkey_read(bytes, &g_back.step);
}

static void t_a_list_that_does_not_fit_is_refused(ctest_t *test) {
    core_str_t bytes = bytes_of_compile(test);
    CHECK_EQ_U64(test, read_with_less_room(bytes, 0), STEPKEY_FINE);
    for (size_t less = 1; less <= 4u; less++) {
        CHECK_EQ_U64(test, read_with_less_room(bytes, less), STEPKEY_NO_ROOM);
        CHECK(test, nothing_read());
    }
}

static void t_a_count_beyond_the_bytes_is_refused(ctest_t *test) {
    core_str_t bytes = bytes_of_compile(test);
    memset(g_copy + ARGUMENTS_AT, UINT8_MAX, sizeof(uint64_t));
    stepkeykit_empty(&g_back);
    g_back.step.argument_count = SIZE_MAX;
    CHECK_EQ_U64(test, stepkey_read(bytes, &g_back.step), STEPKEY_BROKEN);
}

static void t_bytes_in_another_order_are_refused(ctest_t *test) {
    core_str_t bytes = bytes_of_compile(test);
    size_t letter = bytes.len - TAIL_BYTES - OUTPUT_NAME_END + 5u;
    CHECK_EQ_U64(test, (uint64_t)g_copy[letter], 'd');
    g_copy[letter] = 'z';
    CHECK_EQ_U64(test, read_back(bytes), STEPKEY_NOT_SORTED);
    g_copy[letter] = 'o';
    CHECK_EQ_U64(test, read_back(bytes), STEPKEY_TWICE);
}

CTEST_SUITE("stepkey_read", {"reading_back_gives_the_same_step", t_reading_back_gives_the_same_step},
            {"a_step_with_empty_lists_comes_back", t_a_step_with_empty_lists_comes_back},
            {"bytes_that_were_cut_or_grew_are_refused", t_bytes_that_were_cut_or_grew_are_refused},
            {"a_changed_byte_is_refused_or_another_step", t_a_changed_byte_is_refused_or_another_step},
            {"another_form_is_refused", t_another_form_is_refused}, {"a_result_is_no_step", t_a_result_is_no_step},
            {"a_list_that_does_not_fit_is_refused", t_a_list_that_does_not_fit_is_refused},
            {"a_count_beyond_the_bytes_is_refused", t_a_count_beyond_the_bytes_is_refused},
            {"bytes_in_another_order_are_refused", t_bytes_in_another_order_are_refused})
