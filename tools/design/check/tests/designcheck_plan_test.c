#include "ctest/ctest.h"
#include "tools/design/check/tests/designcheck_kit.h"

static char plan_buf[4096];

static void check_bad_step(ctest_t *test) {
    core_str_t bad_step = designcheck_kit_replace((designcheck_edit_buf){plan_buf, sizeof plan_buf}, designcheck_kit_analysis(),
                                                  "release step all\n", "release step bogus\n");
    designcheck_input_file files_bad[] = {
        {core_str_from_cstr("analysis.design"), bad_step},
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files_bad, 4u), 1u);
    CHECK(test, designcheck_kit_has_finding("analysis.design", 13u, "plan_unknown_word"));
    CHECK_EQ_STR(test, designcheck_kit_message("analysis.design", 13u, "plan_unknown_word"),
                 "the release line has a word that is not known: bogus");
}

static void check_step_person_and_figure(ctest_t *test) {
    core_str_t with_person = designcheck_kit_replace((designcheck_edit_buf){plan_buf, sizeof plan_buf}, designcheck_kit_analysis(),
                                                     "release step all\n", "release step person\n");
    designcheck_input_file files_person[] = {
        {core_str_from_cstr("analysis.design"), with_person},
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files_person, 4u), 1u);
    CHECK(test, designcheck_kit_has_finding("analysis.design", 13u, "plan_not_in_a_request"));

    static const core_str_t other_figs[] = {{"door.other", 10}};
    designcheck_options opts = {.figures = other_figs, .figure_count = 1u};
    designcheck_input_file files_fig[] = {
        {core_str_from_cstr("analysis.design"), designcheck_kit_analysis()},
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run_with(files_fig, 4u, &opts), 1u);
    CHECK(test, designcheck_kit_has_finding("analysis.design", 12u, "plan_unknown_figure"));
    CHECK_EQ_STR(test, designcheck_kit_message("analysis.design", 12u, "plan_unknown_figure"),
                 "the application does not count this figure: door.refused");
}

static void t_a_plan_that_cannot_be_read_names_its_line(ctest_t *test) {
    check_bad_step(test);
    check_step_person_and_figure(test);
}

static int run_release_lines(uint32_t count) {
    static char lines[1024];
    core_buf_t into;
    (void)core_buf_init(&into, lines, sizeof lines);
    for (uint32_t share = 1; share < count; share++) {
        core_buf_put_str(&into, core_str_from_cstr("release step share "));
        core_buf_put_u64(&into, share);
        core_buf_put_str(&into, core_str_from_cstr("% wait 1d\n"));
    }
    core_buf_put_str(&into, core_str_from_cstr("release step all\n"));
    core_str_t text = designcheck_kit_replace((designcheck_edit_buf){plan_buf, sizeof plan_buf}, designcheck_kit_analysis(),
                                              "release step share 10% wait 1d good errors=door.refused\nrelease step all\n", lines);
    designcheck_input_file files[] = {
        {core_str_from_cstr("analysis.design"), text},
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
    };
    return designcheck_kit_run(files, 4u);
}

static void t_a_plan_has_room_for_14_release_lines(ctest_t *test) {
    CHECK_EQ_U64(test, (uint64_t)run_release_lines(14u), 0u);
    CHECK_EQ_U64(test, (uint64_t)run_release_lines(15u), 1u);
    CHECK_EQ_STR(test, designcheck_kit_message("analysis.design", 26u, "plan_too_many"),
                 "the release plan has too many steps or too many figures in one step");
}

CTEST_SUITE("designcheck_plan",
            {"a_plan_has_room_for_14_release_lines", t_a_plan_has_room_for_14_release_lines},
            {"a_plan_that_cannot_be_read_names_its_line", t_a_plan_that_cannot_be_read_names_its_line})
