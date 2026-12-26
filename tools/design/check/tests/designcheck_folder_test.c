#include "ctest/ctest.h"
#include "tools/design/check/tests/designcheck_kit.h"

static void t_a_sound_folder_of_three_levels_gives_exit_0(ctest_t *test) {
    designcheck_input_file files[] = {
        {core_str_from_cstr("analysis.design"), designcheck_kit_analysis()},
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
    };
    int code = designcheck_kit_run(files, 4u);
    CHECK_EQ_U64(test, (uint64_t)code, 0u);
    CHECK_EQ_U64(test, designcheck_kit_state.finding_count, 0u);
    CHECK_EQ_U64(test, designcheck_kit_state.summary.parts, 3u);
    CHECK_EQ_U64(test, designcheck_kit_state.summary.events, 2u);
    CHECK_EQ_U64(test, designcheck_kit_state.summary.examples, 4u);
    CHECK_EQ_U64(test, designcheck_kit_state.summary.rules_without_example, 1u);
    CHECK_EQ_U64(test, designcheck_kit_state.summary.modules_without_example, 0u);
    CHECK(test, designcheck_write_plain(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK(test, designcheck_kit_contains("parts: 3\n"));
    CHECK(test, designcheck_kit_contains("events: 2\n"));
    CHECK(test, designcheck_kit_contains("examples: 4\n"));
    CHECK(test, designcheck_kit_contains("rules_without_example: 1\n"));
    CHECK(test, designcheck_kit_contains("modules_without_example: 0\n"));
}

static void t_json_output_lists_findings(ctest_t *test) {
    static char edited[4096];
    core_str_t bad_mid = designcheck_kit_replace((designcheck_edit_buf){edited, sizeof edited}, designcheck_kit_mid_design(),
                                                 "one person yes", "one person unknown pending review");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), bad_mid},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
    };
    int code = designcheck_kit_run(files, 3u);
    CHECK_EQ_U64(test, (uint64_t)code, 1u);
    CHECK(test, designcheck_write_json(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK(test, designcheck_kit_contains("\"file\":\"entry.design\""));
    CHECK(test, designcheck_kit_contains("\"line\":5"));
    CHECK(test, designcheck_kit_contains("\"rule\":\"one_person_unknown\""));
}

static void t_duplicate_part_and_missing_child_are_findings(ctest_t *test) {
    static char edited[4096];
    core_str_t extra_child = designcheck_kit_replace((designcheck_edit_buf){edited, sizeof edited}, designcheck_kit_root_design(),
                                                     "child door.entry\n", "child door.entry\nchild door.missing\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), extra_child},
        {core_str_from_cstr("dup.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
    };
    int code = designcheck_kit_run(files, 4u);
    CHECK_EQ_U64(test, (uint64_t)code, 1u);
    CHECK(test, designcheck_kit_has_finding("dup.design", 3u, "duplicate_part"));
    CHECK(test, designcheck_kit_has_finding("door.design", 12u, "missing_child"));
}

static void t_a_child_of_two_parents_is_a_finding(ctest_t *test) {
    static char edited[4096];
    core_str_t root = designcheck_kit_replace((designcheck_edit_buf){edited, sizeof edited}, designcheck_kit_root_design(), "child door.entry\n",
                                              "child door.entry\nchild door.entry.book\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
        {core_str_from_cstr("door.design"), root},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 3u), 1u);
    CHECK(test, designcheck_kit_has_finding("entry.design", 11u, "two_parents"));
}

CTEST_SUITE("designcheck_folder",
            {"a_sound_folder_of_three_levels_gives_exit_0", t_a_sound_folder_of_three_levels_gives_exit_0},
            {"json_output_lists_findings", t_json_output_lists_findings},
            {"duplicate_part_and_missing_child_are_findings", t_duplicate_part_and_missing_child_are_findings},
            {"a_child_of_two_parents_is_a_finding", t_a_child_of_two_parents_is_a_finding})
