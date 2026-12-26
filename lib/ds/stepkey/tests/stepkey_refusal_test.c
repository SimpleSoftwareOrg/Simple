#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/stepkey/tests/stepkeykit.h"

enum { FIXED_BYTES = 476, LONG_PATH = TREEROWS_PATH_MOST + 1 };

static const stepkey_digest nothing;
static stepkeykit_step g_step;
static stepkeykit_store g_store;
static char g_long[LONG_PATH];

static stepkey_refusal made(ctest_t *test) {
    stepkey_digest key = stepkeykit_digest(1);
    stepkey_store *store = stepkeykit_open(&g_store);
    stepkey_refusal refusal;
    store->bytes = core_str_from_cstr("old");
    refusal = stepkey_make(&g_step.step, store, &key);
    CHECK_EQ_U64(test, stepkeykit_no_digest(&key), refusal != STEPKEY_FINE);
    CHECK_EQ_U64(test, store->bytes.len == 0, refusal != STEPKEY_FINE);
    stepkeykit_compile(&g_step);
    return refusal;
}

static void t_a_step_without_kind_or_form_has_no_key(ctest_t *test) {
    stepkeykit_compile(&g_step);
    g_step.step.form = 0;
    CHECK_EQ_U64(test, made(test), STEPKEY_OTHER_FORM);
    g_step.step.kind = 0;
    CHECK_EQ_U64(test, made(test), STEPKEY_NO_KIND);
    CHECK_EQ_U64(test, made(test), STEPKEY_FINE);
}

static void t_every_limit_must_be_named(ctest_t *test) {
    stepkeykit_compile(&g_step);
    g_step.step.limits.cpu_ms = 0;
    CHECK_EQ_U64(test, made(test), STEPKEY_NO_LIMIT);
    g_step.step.limits.wall_ms = 0;
    CHECK_EQ_U64(test, made(test), STEPKEY_NO_LIMIT);
    g_step.step.limits.memory_bytes = 0;
    CHECK_EQ_U64(test, made(test), STEPKEY_NO_LIMIT);
    g_step.step.limits.processes = 0;
    CHECK_EQ_U64(test, made(test), STEPKEY_NO_LIMIT);
    g_step.step.limits.open_files = 0;
    CHECK_EQ_U64(test, made(test), STEPKEY_NO_LIMIT);
}

static void t_a_missing_digest_gives_no_key(ctest_t *test) {
    stepkeykit_compile(&g_step);
    g_step.step.box = nothing;
    CHECK_EQ_U64(test, made(test), STEPKEY_NO_DIGEST);
    g_step.step.tools = nothing;
    CHECK_EQ_U64(test, made(test), STEPKEY_NO_DIGEST);
    g_step.inputs[2].digest = nothing;
    CHECK_EQ_U64(test, made(test), STEPKEY_NO_DIGEST);
    g_step.step.filter = nothing;
    CHECK_EQ_U64(test, made(test), STEPKEY_FINE);
}

static void t_a_text_with_a_zero_byte_is_refused(ctest_t *test) {
    static const core_str_t zero = {"a\0b", 3};
    stepkeykit_compile(&g_step);
    g_step.arguments[2] = zero;
    CHECK_EQ_U64(test, made(test), STEPKEY_BAD_TEXT);
    g_step.environment[0].name = zero;
    CHECK_EQ_U64(test, made(test), STEPKEY_BAD_TEXT);
    g_step.environment[1].value = zero;
    CHECK_EQ_U64(test, made(test), STEPKEY_BAD_TEXT);
}

static void t_a_name_is_not_empty_and_has_no_equal_sign(ctest_t *test) {
    stepkeykit_compile(&g_step);
    g_step.environment[0].name = core_str_from_cstr("");
    CHECK_EQ_U64(test, made(test), STEPKEY_BAD_NAME);
    g_step.environment[0].name = core_str_from_cstr("A=B");
    CHECK_EQ_U64(test, made(test), STEPKEY_BAD_NAME);
    g_step.environment[0].value = core_str_from_cstr("A=B");
    CHECK_EQ_U64(test, made(test), STEPKEY_FINE);
}

static void t_a_path_stays_inside_the_tree(ctest_t *test) {
    static const char *const paths[] = {"", "/etc/a", "lib/../a", "lib//a", "./a", "lib/"};
    stepkeykit_compile(&g_step);
    for (size_t index = 0; index < sizeof paths / sizeof paths[0]; index++) {
        g_step.inputs[0].path = core_str_from_cstr(paths[index]);
        CHECK_EQ_U64(test, made(test), STEPKEY_BAD_PATH);
        g_step.outputs[0] = core_str_from_cstr(paths[index]);
        CHECK_EQ_U64(test, made(test), STEPKEY_BAD_PATH);
    }
    memset(g_long, 'a', sizeof g_long);
    g_step.outputs[0] = (core_str_t){g_long, LONG_PATH};
    CHECK_EQ_U64(test, made(test), STEPKEY_BAD_PATH);
    g_step.outputs[0] = (core_str_t){g_long, LONG_PATH - 1};
    CHECK_EQ_U64(test, made(test), STEPKEY_FINE);
}

static void t_only_files_programs_and_links_are_inputs(ctest_t *test) {
    static const uint64_t modes[] = {TREEROWS_GONE, TREEROWS_REPOSITORY, TREEROWS_REPOSITORY + 1, UINT64_MAX};
    stepkeykit_compile(&g_step);
    for (size_t index = 0; index < sizeof modes / sizeof modes[0]; index++) {
        g_step.inputs[1].mode = modes[index];
        CHECK_EQ_U64(test, made(test), STEPKEY_BAD_MODE);
    }
    g_step.inputs[1].mode = TREEROWS_LINK;
    CHECK_EQ_U64(test, made(test), STEPKEY_FINE);
}

static void t_the_same_name_twice_is_refused(ctest_t *test) {
    stepkeykit_compile(&g_step);
    g_step.environment[1].name = g_step.environment[0].name;
    CHECK_EQ_U64(test, made(test), STEPKEY_TWICE);
    g_step.inputs[1].path = g_step.inputs[0].path;
    CHECK_EQ_U64(test, made(test), STEPKEY_TWICE);
    g_step.outputs[1] = g_step.outputs[0];
    CHECK_EQ_U64(test, made(test), STEPKEY_TWICE);
}

static void t_values_and_outputs_must_be_sorted(ctest_t *test) {
    stepkeykit_compile(&g_step);
    g_step.environment[0].name = core_str_from_cstr("PATH");
    CHECK_EQ_U64(test, made(test), STEPKEY_NOT_SORTED);
    g_step.outputs[0] = core_str_from_cstr("out/b.o");
    CHECK_EQ_U64(test, made(test), STEPKEY_NOT_SORTED);
}

static void t_a_store_that_is_too_small_gives_no_key(ctest_t *test) {
    stepkey_store store = {.room = g_store.room, .room_bytes = FIXED_BYTES};
    stepkey_digest key = stepkeykit_digest(1);
    stepkeykit_compile(&g_step);
    CHECK_EQ_U64(test, stepkey_make(&g_step.step, &store, &key), STEPKEY_NO_ROOM);
    CHECK(test, stepkeykit_no_digest(&key) && store.bytes.len == 0);
    store.room_bytes = FIXED_BYTES + 1;
    CHECK_EQ_U64(test, stepkey_make(&g_step.step, &store, &key), STEPKEY_FINE);
    CHECK_EQ_U64(test, store.bytes.len, FIXED_BYTES);
    store = (stepkey_store){0};
    CHECK_EQ_U64(test, stepkey_make(&g_step.step, &store, &key), STEPKEY_NO_ROOM);
}

CTEST_SUITE("stepkey_refusal", {"a_step_without_kind_or_form_has_no_key", t_a_step_without_kind_or_form_has_no_key},
            {"every_limit_must_be_named", t_every_limit_must_be_named},
            {"a_missing_digest_gives_no_key", t_a_missing_digest_gives_no_key},
            {"a_text_with_a_zero_byte_is_refused", t_a_text_with_a_zero_byte_is_refused},
            {"a_name_is_not_empty_and_has_no_equal_sign", t_a_name_is_not_empty_and_has_no_equal_sign},
            {"a_path_stays_inside_the_tree", t_a_path_stays_inside_the_tree},
            {"only_files_programs_and_links_are_inputs", t_only_files_programs_and_links_are_inputs},
            {"the_same_name_twice_is_refused", t_the_same_name_twice_is_refused},
            {"values_and_outputs_must_be_sorted", t_values_and_outputs_must_be_sorted},
            {"a_store_that_is_too_small_gives_no_key", t_a_store_that_is_too_small_gives_no_key})
