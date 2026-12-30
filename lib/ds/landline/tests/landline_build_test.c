#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/tests/landline_kit.h"

enum { STACK = 5, WIDE = 20, LANDS = 2, REDS = 3 };

static landline g_line;
static landline g_before;

static void remember(void) {
    memcpy(&g_before, &g_line, sizeof g_before);
}

static void refused(ctest_t *test, landline_rc answer, landline_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void begin_with_builds(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    CHECK_EQ_U64(test, landline_kit_start(&g_line, 1, 1), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_kit_start(&g_line, 2, 4), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_depth(&g_line, 1), 1);
    CHECK_EQ_U64(test, kit_depth(&g_line, 2), 4);
}

static void ends_too_late(ctest_t *test) {
    CHECK_EQ_U64(test, landline_kit_end(&g_line, 2, LANDLINE_DONE, 0), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_kit_build(&g_line, 2)->how, LANDLINE_DONE);
    CHECK_EQ_U64(test, kit_depth(&g_line, 2), KIT_NOT_CURRENT);
}

static void t_a_result_for_an_old_digest_is_not_current(ctest_t *test) {
    begin_with_builds(test);
    (void)kit_leave(&g_line, 2);
    ends_too_late(test);
    CHECK_EQ_U64(test, kit_depth(&g_line, 1), 1);
    begin_with_builds(test);
    (void)kit_leave(&g_line, 4);
    (void)kit_leave(&g_line, STACK);
    (void)kit_join_version(&g_line, STACK + 1, KIT_CHANGE + 4);
    ends_too_late(test);
    CHECK_EQ_U64(test, kit_depth(&g_line, 1), 1);
    begin_with_builds(test);
    (void)kit_main_moved(&g_line, 2);
    ends_too_late(test);
    CHECK_EQ_U64(test, kit_depth(&g_line, 1), KIT_NOT_CURRENT);
}

static void t_a_landed_prefix_keeps_the_builds_behind_it(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    for (uint32_t depth = 0; depth <= STACK; depth++) CHECK_EQ_U64(test, landline_kit_start(&g_line, depth + 1, depth), LANDLINE_APPLIED);
    (void)kit_landing(&g_line, landline_digest(&g_line, LANDS));
    CHECK_EQ_U64(test, kit_landed(&g_line, landline_digest(&g_line, LANDS)), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_depth(&g_line, 1), KIT_NOT_CURRENT);
    CHECK_EQ_U64(test, kit_depth(&g_line, 2), KIT_NOT_CURRENT);
    for (uint32_t depth = LANDS; depth <= STACK; depth++) CHECK_EQ_U64(test, kit_depth(&g_line, depth + 1), depth - LANDS);
}

static void t_a_build_keeps_its_start(ctest_t *test) {
    landline_fact start = {.kind = LANDLINE_BUILD_STARTED, .build = 6, .depth = 1, .machine = 7, .time_s = 100};
    CHECK(test, landline_kit_begin(&g_line, STACK));
    start.digest = landline_digest(&g_line, 1);
    CHECK_EQ_U64(test, landline_apply(&g_line, &start), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.builds[0].number, 6);
    CHECK_EQ_U64(test, g_line.builds[0].digest, start.digest);
    CHECK_EQ_U64(test, g_line.builds[0].machine, 7);
    CHECK_EQ_U64(test, g_line.builds[0].started_s, 100);
    CHECK_EQ_U64(test, g_line.builds[0].how, LANDLINE_RUNNING);
}

static void t_a_build_keeps_its_end(ctest_t *test) {
    static const landline_fact end = {
        .kind = LANDLINE_BUILD_ENDED, .build = 1, .how = LANDLINE_MACHINE_FAILED, .required = 9, .seen = 8, .reds = 2, .named_reds = {11, 12}};
    begin_with_builds(test);
    CHECK_EQ_U64(test, landline_apply(&g_line, &end), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.builds[0].how, LANDLINE_MACHINE_FAILED);
    CHECK_EQ_U64(test, g_line.builds[0].required, 9);
    CHECK_EQ_U64(test, g_line.builds[0].seen, 8);
    CHECK_EQ_U64(test, g_line.builds[0].reds, 2);
    CHECK_EQ_U64(test, g_line.builds[0].named_reds[1], 12);
    CHECK_EQ_U64(test, g_line.builds[0].cleared, 0);
}

static void t_a_repeat_replaces_the_build_of_the_same_digest(ctest_t *test) {
    begin_with_builds(test);
    (void)landline_kit_end(&g_line, 1, LANDLINE_DONE, REDS);
    (void)kit_clear(&g_line, 1, KIT_CHECK);
    CHECK_EQ_U64(test, landline_kit_start(&g_line, 3, 1), LANDLINE_APPLIED);
    CHECK(test, landline_kit_build(&g_line, 1) == NULL);
    CHECK_EQ_U64(test, kit_depth(&g_line, 3), 1);
    CHECK_EQ_U64(test, landline_kit_build(&g_line, 3)->how, LANDLINE_RUNNING);
    CHECK(test, landline_kit_build(&g_line, 3)->reds == 0 && landline_kit_build(&g_line, 3)->cleared == 0);
    CHECK_EQ_U64(test, kit_depth(&g_line, 2), 4);
    remember();
    refused(test, landline_kit_end(&g_line, 1, LANDLINE_DONE, 0), LANDLINE_NO_SUCH_BUILD);
}

static void pushes_out(ctest_t *test, uint32_t build, uint32_t depth, uint32_t old) {
    CHECK(test, landline_kit_build(&g_line, old) != NULL);
    CHECK_EQ_U64(test, landline_kit_start(&g_line, build, depth), LANDLINE_APPLIED);
    CHECK(test, landline_kit_build(&g_line, old) == NULL);
    CHECK_EQ_U64(test, kit_depth(&g_line, build), depth);
}

static void t_an_eighteenth_digest_pushes_out_the_oldest_that_is_not_current(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, WIDE));
    for (uint32_t build = 1; build <= LANDLINE_BUILDS; build++) CHECK_EQ_U64(test, landline_kit_start(&g_line, build, build), LANDLINE_APPLIED);
    remember();
    refused(test, landline_kit_start(&g_line, LANDLINE_BUILDS + 1, LANDLINE_BUILDS + 1), LANDLINE_BUILDS_FULL);
    (void)kit_leave(&g_line, 10);
    pushes_out(test, 18, 12, 10);
    pushes_out(test, 19, 13, 11);
    for (uint32_t build = 1; build < 10; build++) CHECK_EQ_U64(test, kit_depth(&g_line, build), build);
    (void)kit_main_moved(&g_line, 2);
    for (uint32_t build = 1; build < 10; build++) pushes_out(test, 19 + build, build, build);
    pushes_out(test, 29, 10, 12);
}

static void t_the_state_has_the_size_the_readme_names(ctest_t *test) {
    CHECK_EQ_U64(test, LANDLINE_BUILDS, 17);
    CHECK_EQ_U64(test, sizeof g_line, 3216);
}

static void t_a_build_needs_a_new_number_and_a_present_stack(ctest_t *test) {
    landline_fact start = {.kind = LANDLINE_BUILD_STARTED, .build = 3, .depth = 2};
    begin_with_builds(test);
    remember();
    refused(test, landline_kit_start(&g_line, 2, 3), LANDLINE_BUILD_KNOWN);
    refused(test, landline_kit_start(&g_line, 1, 3), LANDLINE_BUILD_KNOWN);
    refused(test, landline_kit_start(&g_line, 3, STACK + 1), LANDLINE_NO_SUCH_STACK);
    start.digest = landline_digest(&g_line, 3);
    refused(test, landline_apply(&g_line, &start), LANDLINE_NO_SUCH_STACK);
}

static void t_no_stack_is_present_before_main_is_known(ctest_t *test) {
    uint32_t depth;
    memset(&g_line, 0, sizeof g_line);
    (void)landline_kit_join(&g_line, 1);
    CHECK(test, !landline_depth_of(&g_line, 0, &depth));
    remember();
    refused(test, landline_kit_start(&g_line, 1, 0), LANDLINE_NO_SUCH_STACK);
    refused(test, landline_kit_start(&g_line, 1, 1), LANDLINE_NO_SUCH_STACK);
}

static void t_a_build_ends_once(ctest_t *test) {
    begin_with_builds(test);
    remember();
    refused(test, landline_kit_end(&g_line, 0, LANDLINE_DONE, 0), LANDLINE_NO_SUCH_BUILD);
    refused(test, landline_kit_end(&g_line, 3, LANDLINE_DONE, 0), LANDLINE_NO_SUCH_BUILD);
    refused(test, landline_kit_end(&g_line, 1, LANDLINE_RUNNING, 0), LANDLINE_UNKNOWN_FACT);
    CHECK_EQ_U64(test, landline_kit_end(&g_line, 1, LANDLINE_VOID, 0), LANDLINE_APPLIED);
    remember();
    refused(test, landline_kit_end(&g_line, 1, LANDLINE_DONE, 0), LANDLINE_BUILD_OVER);
}

static void t_only_a_named_red_is_cleared_and_only_once(ctest_t *test) {
    begin_with_builds(test);
    (void)landline_kit_end(&g_line, 1, LANDLINE_DONE, REDS);
    remember();
    refused(test, kit_clear(&g_line, 3, KIT_CHECK), LANDLINE_NO_SUCH_BUILD);
    refused(test, kit_clear(&g_line, 2, KIT_CHECK), LANDLINE_NO_SUCH_RED);
    refused(test, kit_clear(&g_line, 1, 0), LANDLINE_NO_SUCH_RED);
    CHECK_EQ_U64(test, kit_clear(&g_line, 1, KIT_CHECK + 2), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_kit_build(&g_line, 1)->cleared, 4);
    remember();
    refused(test, kit_clear(&g_line, 1, KIT_CHECK + 2), LANDLINE_NO_SUCH_RED);
    CHECK_EQ_U64(test, kit_clear(&g_line, 1, KIT_CHECK), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_kit_build(&g_line, 1)->cleared, 5);
    CHECK_EQ_U64(test, landline_kit_build(&g_line, 1)->reds, REDS);
}

static void t_more_reds_than_named_ones_are_counted(ctest_t *test) {
    begin_with_builds(test);
    (void)landline_kit_end(&g_line, 1, LANDLINE_DONE, LANDLINE_NAMED_REDS + 1);
    CHECK_EQ_U64(test, landline_kit_build(&g_line, 1)->reds, LANDLINE_NAMED_REDS + 1);
    for (uint32_t red = 0; red < LANDLINE_NAMED_REDS; red++) CHECK_EQ_U64(test, kit_clear(&g_line, 1, KIT_CHECK + red), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_kit_build(&g_line, 1)->cleared, UINT16_MAX);
    remember();
    refused(test, kit_clear(&g_line, 1, KIT_CHECK + LANDLINE_NAMED_REDS), LANDLINE_NO_SUCH_RED);
    refused(test, kit_clear(&g_line, 1, landline_kit_build(&g_line, 2)->digest & UINT32_MAX), LANDLINE_NO_SUCH_RED);
}

static void t_builds_go_on_during_a_landing(ctest_t *test) {
    begin_with_builds(test);
    (void)kit_landing(&g_line, landline_digest(&g_line, 1));
    CHECK_EQ_U64(test, landline_kit_start(&g_line, 3, STACK), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, landline_kit_end(&g_line, 2, LANDLINE_DONE, 1), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, kit_clear(&g_line, 2, KIT_CHECK), LANDLINE_APPLIED);
}

static void t_the_second_arrival_of_a_new_fact_changes_nothing(ctest_t *test) {
    CHECK(test, landline_kit_begin(&g_line, STACK));
    CHECK_EQ_U64(test, landline_kit_start(&g_line, 1, 2), LANDLINE_APPLIED);
    remember();
    refused(test, landline_kit_start(&g_line, 1, 2), LANDLINE_BUILD_KNOWN);
    CHECK_EQ_U64(test, landline_kit_end(&g_line, 1, LANDLINE_DONE, REDS), LANDLINE_APPLIED);
    remember();
    refused(test, landline_kit_end(&g_line, 1, LANDLINE_DONE, REDS), LANDLINE_BUILD_OVER);
    refused(test, landline_kit_start(&g_line, 1, 2), LANDLINE_BUILD_KNOWN);
    CHECK_EQ_U64(test, kit_clear(&g_line, 1, KIT_CHECK), LANDLINE_APPLIED);
    remember();
    refused(test, kit_clear(&g_line, 1, KIT_CHECK), LANDLINE_NO_SUCH_RED);
    CHECK_EQ_U64(test, kit_hold(&g_line, 2, 1), LANDLINE_APPLIED);
    remember();
    refused(test, kit_hold(&g_line, 2, 1), LANDLINE_HELD_ALREADY);
}

CTEST_SUITE("landline_build",
            {"a_result_for_an_old_digest_is_not_current", t_a_result_for_an_old_digest_is_not_current},
            {"a_landed_prefix_keeps_the_builds_behind_it", t_a_landed_prefix_keeps_the_builds_behind_it},
            {"a_build_keeps_its_start", t_a_build_keeps_its_start},
            {"a_build_keeps_its_end", t_a_build_keeps_its_end},
            {"a_repeat_replaces_the_build_of_the_same_digest", t_a_repeat_replaces_the_build_of_the_same_digest},
            {"an_eighteenth_digest_pushes_out_the_oldest_that_is_not_current",
             t_an_eighteenth_digest_pushes_out_the_oldest_that_is_not_current},
            {"the_state_has_the_size_the_readme_names", t_the_state_has_the_size_the_readme_names},
            {"a_build_needs_a_new_number_and_a_present_stack", t_a_build_needs_a_new_number_and_a_present_stack},
            {"no_stack_is_present_before_main_is_known", t_no_stack_is_present_before_main_is_known},
            {"a_build_ends_once", t_a_build_ends_once},
            {"only_a_named_red_is_cleared_and_only_once", t_only_a_named_red_is_cleared_and_only_once},
            {"more_reds_than_named_ones_are_counted", t_more_reds_than_named_ones_are_counted},
            {"builds_go_on_during_a_landing", t_builds_go_on_during_a_landing},
            {"the_second_arrival_of_a_new_fact_changes_nothing", t_the_second_arrival_of_a_new_fact_changes_nothing})
