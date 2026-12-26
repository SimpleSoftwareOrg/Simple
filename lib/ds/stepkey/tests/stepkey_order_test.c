#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/stepkey/tests/stepkeykit.h"

enum { ORDERS = 6, INPUTS = 3, MANY = 1000, PATH_ROOM = 8, LARGE_ROOM = 65536, STRIDES = 4, DECIMAL = 10 };

static stepkeykit_step g_step;
static stepkeykit_store g_store;
static stepkey_file g_files[MANY];
static char g_paths[MANY][PATH_ROOM];
static char g_large[LARGE_ROOM];

static void lay_inputs(uint32_t order) {
    static const uint32_t orders[ORDERS][INPUTS] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    stepkey_file files[INPUTS];
    memcpy(files, g_step.inputs, sizeof files);
    for (uint32_t index = 0; index < INPUTS; index++) g_step.inputs[index] = files[orders[order][index]];
}

static void t_the_order_in_which_inputs_were_found_does_not_matter(ctest_t *test) {
    stepkey_digest first;
    stepkeykit_compile(&g_step);
    first = stepkeykit_key(&g_step.step);
    CHECK(test, !stepkeykit_no_digest(&first));
    for (uint32_t order = 1; order < ORDERS; order++) {
        stepkey_digest key;
        stepkeykit_compile(&g_step);
        lay_inputs(order);
        CHECK_EQ_U64(test, stepkey_make(&g_step.step, stepkeykit_open(&g_store), &key), STEPKEY_NOT_SORTED);
        stepkey_sort(&g_step.step);
        key = stepkeykit_key(&g_step.step);
        CHECK(test, stepkeykit_same_digest(&first, &key));
    }
}

static void t_values_and_outputs_have_one_order_too(ctest_t *test) {
    static stepkeykit_step sorted;
    stepkey_pair pair;
    core_str_t output;
    stepkeykit_compile(&sorted);
    stepkeykit_compile(&g_step);
    pair = g_step.environment[0];
    g_step.environment[0] = g_step.environment[1];
    g_step.environment[1] = pair;
    output = g_step.outputs[0];
    g_step.outputs[0] = g_step.outputs[1];
    g_step.outputs[1] = output;
    stepkey_sort(&g_step.step);
    CHECK(test, stepkeykit_same_step(&g_step.step, &sorted.step));
}

static void t_the_order_of_the_arguments_matters(ctest_t *test) {
    core_str_t argument;
    stepkey_digest first;
    stepkey_digest second;
    stepkeykit_compile(&g_step);
    first = stepkeykit_key(&g_step.step);
    argument = g_step.arguments[0];
    g_step.arguments[0] = g_step.arguments[1];
    g_step.arguments[1] = argument;
    stepkey_sort(&g_step.step);
    CHECK(test, core_str_eq(g_step.arguments[1], argument));
    second = stepkeykit_key(&g_step.step);
    CHECK(test, !stepkeykit_no_digest(&second) && !stepkeykit_same_digest(&first, &second));
}

static void t_names_are_sorted_by_their_bytes(ctest_t *test) {
    static const char *const names[] = {"a", "a-b", "a/x", "aa", "b", "\xff"};
    enum { NAMES = sizeof names / sizeof names[0] };
    stepkey_digest key;
    stepkeykit_compile(&g_step);
    for (uint32_t index = 0; index < NAMES; index++) g_step.outputs[NAMES - 1u - index] = core_str_from_cstr(names[index]);
    g_step.step.output_count = NAMES;
    stepkey_sort(&g_step.step);
    for (uint32_t index = 0; index < NAMES; index++) {
        CHECK(test, core_str_eq(g_step.outputs[index], core_str_from_cstr(names[index])));
    }
    key = stepkeykit_key(&g_step.step);
    CHECK(test, !stepkeykit_no_digest(&key));
}

static void write_path(char *path, uint32_t number) {
    for (uint32_t place = PATH_ROOM - 1u; place > 0; place--) {
        static const char digits[] = "0123456789";
        path[place - 1u] = digits[number % DECIMAL];
        number /= DECIMAL;
    }
}

static void lay_many(uint32_t count, uint32_t stride) {
    memset(g_paths, 0, sizeof g_paths);
    for (uint32_t index = 0; index < count; index++) {
        uint32_t number = (index * stride) % MANY;
        write_path(g_paths[index], number);
        g_files[index] = stepkeykit_file(g_paths[index], TREEROWS_PLAIN, 1);
        memcpy(g_files[index].digest.bytes, &number, sizeof number);
    }
}

static stepkey_digest key_of_many(ctest_t *test, uint32_t count, uint32_t stride) {
    stepkey_store store = {.room = g_large, .room_bytes = sizeof g_large};
    stepkey_digest key;
    stepkeykit_compile(&g_step);
    lay_many(count, stride);
    g_step.step.inputs = g_files;
    g_step.step.input_count = count;
    stepkey_sort(&g_step.step);
    CHECK_EQ_U64(test, stepkey_make(&g_step.step, &store, &key), STEPKEY_FINE);
    return key;
}

static void t_many_inputs_are_sorted(ctest_t *test) {
    static const uint32_t strides[STRIDES] = {999, 7, 333, 501};
    stepkey_digest first = key_of_many(test, MANY, 1);
    for (uint32_t index = 0; index < STRIDES; index++) {
        stepkey_digest key = key_of_many(test, MANY, strides[index]);
        CHECK(test, stepkeykit_same_digest(&first, &key));
    }
    for (uint32_t count = 0; count < 2u * STEPKEY_DIGEST_BYTES; count++) (void)key_of_many(test, count, strides[1]);
}

CTEST_SUITE("stepkey_order",
            {"the_order_in_which_inputs_were_found_does_not_matter", t_the_order_in_which_inputs_were_found_does_not_matter},
            {"values_and_outputs_have_one_order_too", t_values_and_outputs_have_one_order_too},
            {"the_order_of_the_arguments_matters", t_the_order_of_the_arguments_matters},
            {"names_are_sorted_by_their_bytes", t_names_are_sorted_by_their_bytes},
            {"many_inputs_are_sorted", t_many_inputs_are_sorted})
