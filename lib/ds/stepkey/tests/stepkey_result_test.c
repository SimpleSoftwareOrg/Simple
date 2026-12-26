#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/stepkey/tests/stepkeykit.h"

enum { OUTPUTS = 2, FIELDS = 6, STATES = FIELDS + 1, FIXED_BYTES = 180 };

_Static_assert(sizeof(stepkey_result) == sizeof(void *) + sizeof(size_t) + sizeof(uint64_t) + sizeof(stepkey_digest),
               "a new field of a result needs a case in change");

static stepkeykit_step g_step;
static stepkeykit_store g_store;
static stepkey_file g_outputs[OUTPUTS];
static stepkey_result g_result;
static stepkey_digest g_digests[STATES];

static void compiled(void) {
    g_outputs[0] = stepkeykit_file("out/a.d", TREEROWS_PLAIN, 8);
    g_outputs[1] = stepkeykit_file("out/a.o", TREEROWS_PLAIN, 9);
    g_result = (stepkey_result){.outputs = g_outputs, .output_count = OUTPUTS, .texts = stepkeykit_digest(10)};
}

static stepkey_refusal digest_now(stepkey_digest *digest) {
    return stepkey_result_digest(&g_result, stepkeykit_open(&g_store), digest);
}

static void t_the_digest_of_a_result_is_fixed(ctest_t *test) {
    static const stepkey_digest fixed = {{
        0x2b, 0xb8, 0xee, 0x72, 0x90, 0x28, 0x4b, 0x34, 0xf4, 0x20, 0x50, 0x81, 0x21, 0x1e, 0x58, 0x0b,
        0x86, 0x17, 0x3e, 0x5d, 0x92, 0x79, 0xa7, 0x49, 0x12, 0x8d, 0x24, 0x85, 0x88, 0x1a, 0x4f, 0xa4,
    }};
    stepkey_digest digest;
    compiled();
    CHECK_EQ_U64(test, digest_now(&digest), STEPKEY_FINE);
    CHECK_EQ_U64(test, g_store.store.bytes.len, FIXED_BYTES);
    CHECK_EQ_MEM(test, digest.bytes, sizeof digest.bytes, fixed.bytes, sizeof fixed.bytes);
}

static void change(uint32_t field) {
    switch (field) {
        case 0: g_outputs[1].path = core_str_from_cstr("out/b.o"); break;
        case 1: g_outputs[1].mode = TREEROWS_EXECUTABLE; break;
        case 2: g_outputs[1].digest.bytes[0]++; break;
        case 3: g_result.output_count--; break;
        case 4: g_result.exit_code++; break;
        default: g_result.texts.bytes[0]++; break;
    }
}

static void t_every_field_changes_the_digest_of_a_result(ctest_t *test) {
    for (uint32_t state = 0; state < STATES; state++) {
        compiled();
        if (state != 0) change(state - 1u);
        CHECK_EQ_U64(test, digest_now(&g_digests[state]), STEPKEY_FINE);
        for (uint32_t before = 0; before < state; before++) {
            CHECK(test, !stepkeykit_same_digest(&g_digests[state], &g_digests[before]));
        }
    }
}

static stepkey_digest key_of_follower(void) {
    stepkeykit_compile(&g_step);
    g_step.step.inputs = g_result.outputs;
    g_step.step.input_count = g_result.output_count;
    return stepkeykit_key(&g_step.step);
}

static void t_equal_outputs_give_the_followers_the_same_key(ctest_t *test) {
    stepkey_digest keys[2];
    stepkey_digest followers[3];
    stepkeykit_compile(&g_step);
    keys[0] = stepkeykit_key(&g_step.step);
    compiled();
    followers[0] = key_of_follower();
    stepkeykit_compile(&g_step);
    g_step.inputs[0].digest.bytes[0]++;
    keys[1] = stepkeykit_key(&g_step.step);
    compiled();
    g_result.texts = stepkeykit_digest(11);
    followers[1] = key_of_follower();
    g_outputs[1].digest.bytes[0]++;
    followers[2] = key_of_follower();
    CHECK(test, !stepkeykit_no_digest(&followers[0]) && !stepkeykit_no_digest(&followers[2]));
    CHECK(test, !stepkeykit_same_digest(&keys[0], &keys[1]));
    CHECK(test, stepkeykit_same_digest(&followers[0], &followers[1]));
    CHECK(test, !stepkeykit_same_digest(&followers[0], &followers[2]));
}

static void t_the_order_in_which_outputs_were_found_does_not_matter(ctest_t *test) {
    stepkey_digest first;
    stepkey_digest second;
    stepkey_file file;
    compiled();
    CHECK_EQ_U64(test, digest_now(&first), STEPKEY_FINE);
    file = g_outputs[0];
    g_outputs[0] = g_outputs[1];
    g_outputs[1] = file;
    CHECK_EQ_U64(test, digest_now(&second), STEPKEY_NOT_SORTED);
    CHECK(test, stepkeykit_no_digest(&second));
    stepkey_result_sort(&g_result);
    CHECK_EQ_U64(test, digest_now(&second), STEPKEY_FINE);
    CHECK(test, stepkeykit_same_digest(&first, &second));
}

static void t_a_result_without_its_texts_is_refused(ctest_t *test) {
    stepkey_digest digest;
    compiled();
    g_result.texts = stepkeykit_digest(0);
    CHECK_EQ_U64(test, digest_now(&digest), STEPKEY_NO_DIGEST);
    CHECK(test, stepkeykit_no_digest(&digest) && g_store.store.bytes.len == 0);
}

CTEST_SUITE("stepkey_result", {"the_digest_of_a_result_is_fixed", t_the_digest_of_a_result_is_fixed},
            {"every_field_changes_the_digest_of_a_result", t_every_field_changes_the_digest_of_a_result},
            {"equal_outputs_give_the_followers_the_same_key", t_equal_outputs_give_the_followers_the_same_key},
            {"the_order_in_which_outputs_were_found_does_not_matter", t_the_order_in_which_outputs_were_found_does_not_matter},
            {"a_result_without_its_texts_is_refused", t_a_result_without_its_texts_is_refused})
