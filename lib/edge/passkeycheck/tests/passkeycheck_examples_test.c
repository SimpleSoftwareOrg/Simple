#include "ctest/ctest.h"
#include "lib/edge/passkeycheck/tests/examples.h"
#include "lib/edge/passkeycheck/tests/passkeycheck_kit.h"

static passkeycheck_code wanted_for(const passkeycheck_example *example, bool verified) {
    if (example->framed) {
        return PASSKEYCHECK_E_FRAME;
    }
    return verified ? PASSKEYCHECK_OK : PASSKEYCHECK_E_NOT_VERIFIED;
}

static bool verified_now(void) {
    return (passkeycheck_kit_now.device[PASSKEYCHECK_KIT_FLAGS_AT] & PASSKEYDATA_VERIFIED) != 0;
}

static void t_the_examples_of_the_standard_pass(ctest_t *test) {
    size_t touches = 0;
    size_t made = 0;
    for (size_t index = 0; index < PASSKEYCHECK_EXAMPLES; index++) {
        const passkeycheck_example *example = &passkeycheck_examples[index];
        passkeycheck_code wanted;
        passkeycheck_kit_used_example(example);
        wanted = wanted_for(example, verified_now());
        CHECK_EQ_I64(test, passkeycheck_kit_touch(), wanted);
        touches += wanted == PASSKEYCHECK_OK ? 1u : 0u;
        passkeycheck_kit_made_example(example);
        wanted = wanted_for(example, verified_now());
        CHECK_EQ_I64(test, passkeycheck_kit_new(), wanted);
        made += wanted == PASSKEYCHECK_OK ? 1u : 0u;
    }
    CHECK_EQ_U64(test, touches, 3);
    CHECK_EQ_U64(test, made, 4);
}

static void t_the_other_examples_lack_only_the_person_verified(ctest_t *test) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    for (size_t index = 0; index < PASSKEYCHECK_EXAMPLES; index++) {
        const passkeycheck_example *example = &passkeycheck_examples[index];
        bool verified;
        passkeycheck_kit_made_example(example);
        kit->device[PASSKEYCHECK_KIT_FLAGS_AT] |= PASSKEYDATA_VERIFIED;
        CHECK_EQ_I64(test, passkeycheck_kit_new(), wanted_for(example, true));
        passkeycheck_kit_used_example(example);
        verified = verified_now();
        kit->device[PASSKEYCHECK_KIT_FLAGS_AT] |= PASSKEYDATA_VERIFIED;
        if (!example->framed && !verified) {
            CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_SIGNATURE);
        }
    }
}

static void t_the_examples_inside_a_foreign_frame_are_refused(ctest_t *test) {
    for (size_t index = 2; index < 4; index++) {
        passkeycheck_kit_used_example(&passkeycheck_examples[index]);
        CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_FRAME);
        passkeycheck_kit_made_example(&passkeycheck_examples[index]);
        CHECK_EQ_I64(test, passkeycheck_kit_new(), PASSKEYCHECK_E_FRAME);
    }
}

CTEST_SUITE("passkeycheck_examples", {"the_examples_of_the_standard_pass", t_the_examples_of_the_standard_pass},
            {"the_other_examples_lack_only_the_person_verified", t_the_other_examples_lack_only_the_person_verified},
            {"the_examples_inside_a_foreign_frame_are_refused", t_the_examples_inside_a_foreign_frame_are_refused})
