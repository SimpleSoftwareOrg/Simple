#include <stddef.h>

#include "apps/factory/image/image_factory_life.h"
#include "apps/factory/image/image_tests_life_test_sh.h"
#include "apps/factory/launch/tests/scriptbox.h"
#include "ctest/ctest.h"

static scriptbox_end life_part(const char *part) {
    const scriptbox_file files[] = {
        {"factory-life", factory_image_factory_life_bytes, factory_image_factory_life_bytes_len},
        {"life_test.sh", factory_image_tests_life_test_sh_bytes, factory_image_tests_life_test_sh_bytes_len},
    };
    const scriptbox box = {.files = files, .file_count = sizeof files / sizeof files[0], .script = "life_test.sh"};
    return scriptbox_run(&box, part);
}

static void t_an_agent_that_went_silent_is_ended(ctest_t *test) {
    CHECK_EQ_I64(test, life_part("ends"), SCRIPTBOX_PASSED);
}

static void t_an_agent_that_works_or_talks_goes_on(ctest_t *test) {
    CHECK_EQ_I64(test, life_part("goes_on"), SCRIPTBOX_PASSED);
}

static void t_the_agents_own_end_is_passed_on(ctest_t *test) {
    CHECK_EQ_I64(test, life_part("codes"), SCRIPTBOX_PASSED);
}

static void t_output_held_after_the_end_is_watched(ctest_t *test) {
    CHECK_EQ_I64(test, life_part("after"), SCRIPTBOX_PASSED);
}

CTEST_SUITE("factory_image_life", {"an_agent_that_went_silent_is_ended", t_an_agent_that_went_silent_is_ended},
            {"an_agent_that_works_or_talks_goes_on", t_an_agent_that_works_or_talks_goes_on},
            {"the_agents_own_end_is_passed_on", t_the_agents_own_end_is_passed_on},
            {"output_held_after_the_end_is_watched", t_output_held_after_the_end_is_watched})
