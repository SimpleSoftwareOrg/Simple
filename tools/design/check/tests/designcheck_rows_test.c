#include <stdio.h>

#include "ctest/ctest.h"
#include "tools/design/check/tests/designcheck_kit.h"

enum { MANY_FILES = 9, MANY_BYTES = 8192 };

static char edit_first[4096];
static char edit_second[4096];
static char edit_third[4096];
static char many_texts[MANY_FILES][MANY_BYTES];
static char many_names[MANY_FILES][32];
static designcheck_input_file many_files[MANY_FILES];

static core_str_t edit(char *into, core_str_t source, const char *old_text, const char *new_text) {
    return designcheck_kit_replace((designcheck_edit_buf){into, sizeof edit_first}, source, old_text, new_text);
}

static int run_three(core_str_t root, core_str_t mid, core_str_t leaf) {
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), root},
        {core_str_from_cstr("entry.design"), mid},
        {core_str_from_cstr("book.design"), leaf},
    };
    return designcheck_kit_run(files, 3u);
}

static int run_leaf(const char *old_text, const char *new_text) {
    core_str_t leaf = edit(edit_first, designcheck_kit_leaf_design(), old_text, new_text);
    return run_three(designcheck_kit_root_design(), designcheck_kit_mid_design(), leaf);
}

static void t_no_child_sends_names_the_line_that_no_child_serves(ctest_t *test) {
    core_str_t root = edit(edit_first, designcheck_kit_root_design(), "out door.refused to record\n",
                           "out door.refused to record\nout door.refused to outside\n");
    CHECK_EQ_U64(test, (uint64_t)run_three(root, designcheck_kit_mid_design(), designcheck_kit_leaf_design()), 1u);
    CHECK_EQ_U64(test, designcheck_kit_state.finding_count, 1u);
    CHECK(test, designcheck_kit_has_finding("door.design", 8u, "no_child_sends"));
    core_str_t mid = edit(edit_second, designcheck_kit_mid_design(), "out door.refused to record\n", "");
    CHECK_EQ_U64(test, (uint64_t)run_three(root, mid, designcheck_kit_leaf_design()), 1u);
    CHECK_EQ_U64(test, designcheck_kit_count_rule("no_child_sends"), 2u);
    CHECK_EQ_STR(test, designcheck_kit_message("door.design", 7u, "no_child_sends"),
                 "the event door.refused is recorded here, but no part below door records it or sends it to door");
    CHECK_EQ_STR(test, designcheck_kit_message("door.design", 8u, "no_child_sends"),
                 "the event door.refused goes out here, but no part below door sends it to door");
}

static void t_own_ancestor_names_the_child_line_of_the_circle(ctest_t *test) {
    static const char beside[] =
        "form 1\nkind design\nname door.ok\ngoal Ok.\none person yes\nin door.scan from door\nmodule systems/door/ok\nrisk low ok\n";
    core_str_t root = edit(edit_first, designcheck_kit_root_design(), "child door.entry\n", "child door.ok\nchild door.entry\n");
    core_str_t mid = edit(edit_second, designcheck_kit_mid_design(), "child door.entry.book\n", "child door\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), root},
        {core_str_from_cstr("entry.design"), mid},
        {core_str_from_cstr("ok.design"), core_str_from_cstr(beside)},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 3u), 1u);
    CHECK_EQ_U64(test, designcheck_kit_state.finding_count, 1u);
    CHECK(test, designcheck_kit_has_finding("door.design", 12u, "own_ancestor"));
}

static void t_own_ancestor_names_a_child_line_in_another_file(ctest_t *test) {
    core_str_t root = edit(edit_first, designcheck_kit_root_design(), "child door.entry\n", "module systems/door\n");
    core_str_t mid = edit(edit_second, designcheck_kit_mid_design(), "child door.entry.book\n", "child door\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), root},
        {core_str_from_cstr("entry.design"), mid},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 2u), 1u);
    CHECK_EQ_U64(test, designcheck_kit_count_rule("own_ancestor"), 1u);
    CHECK(test, designcheck_kit_has_finding("entry.design", 11u, "own_ancestor"));
}

static void t_ring_names_the_line_that_closes_it(ctest_t *test) {
    core_str_t leaf = edit(edit_first, designcheck_kit_leaf_design(), "outside scanner hardware\n", "");
    core_str_t near = edit(edit_second, leaf, "on door.scan gives door.refused\n",
                           "on door.extra gives door.scan\non door.scan gives door.scan\n");
    CHECK_EQ_U64(test, (uint64_t)run_three(designcheck_kit_root_design(), designcheck_kit_mid_design(), near), 1u);
    CHECK_EQ_U64(test, designcheck_kit_count_rule("ring"), 1u);
    CHECK(test, designcheck_kit_has_finding("book.design", 9u, "ring"));
    core_str_t far = edit(edit_third, leaf, "on door.scan gives door.refused\n",
                          "on door.extra gives door.scan\non door.scan gives door.refused\non door.refused gives door.scan\n");
    CHECK_EQ_U64(test, (uint64_t)run_three(designcheck_kit_root_design(), designcheck_kit_mid_design(), far), 1u);
    CHECK_EQ_U64(test, designcheck_kit_count_rule("ring"), 1u);
    CHECK(test, designcheck_kit_has_finding("book.design", 10u, "ring"));
}

static void t_other_layout_names_the_line_with_the_other_fields(ctest_t *test) {
    static const char root[] =
        "form 1\nkind design\nname door\ngoal Root.\none person yes\n"
        "in door.scan from scanner\nout door.reply to record\non door.scan gives door.reply\n"
        "event door.reply draft ticket:u64\nchild door.entry\nrisk low ok\n";
    static const char below[] =
        "form 1\nkind design\nname door.entry\ngoal Mid.\none person yes\n"
        "in door.scan from door\nin door.reply from door\nout door.reply to record\non door.scan gives door.reply\n"
        "event door.reply draft ticket:u32\nmodule systems/door/entry\nrisk low ok\n";
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), core_str_from_cstr(root)},
        {core_str_from_cstr("entry.design"), core_str_from_cstr(below)},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 2u), 1u);
    CHECK_EQ_U64(test, designcheck_kit_count_rule("other_layout"), 1u);
    CHECK(test, designcheck_kit_has_finding("entry.design", 8u, "other_layout"));
    CHECK(test, designcheck_kit_has_finding("entry.design", 7u, "no_sender"));
}

static void t_events_of_an_example_alone_are_not_counted(ctest_t *test) {
    core_str_t typo = edit(edit_first, designcheck_kit_analysis(), "when door.scan", "when door.typo");
    designcheck_input_file files[] = {
        {core_str_from_cstr("analysis.design"), typo},
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 4u), 1u);
    CHECK_EQ_U64(test, designcheck_kit_state.summary.events, 2u);
    CHECK_EQ_U64(test, designcheck_kit_state.finding_count, 1u);
    CHECK(test, designcheck_kit_has_finding("analysis.design", 15u, "path_unknown"));
}

static void t_each_unknown_partner_is_a_finding(ctest_t *test) {
    CHECK_EQ_U64(test, (uint64_t)run_leaf("out door.refused to record\n",
                                          "out door.refused to record\nout door.refused to ghost_a\nout door.refused to ghost_b\n"), 1u);
    CHECK_EQ_U64(test, designcheck_kit_state.finding_count, 2u);
    CHECK_EQ_STR(test, designcheck_kit_message("book.design", 8u, "no_receiver"),
                 "the event door.refused goes out here to ghost_a, but the folder has no part ghost_a");
    CHECK_EQ_STR(test, designcheck_kit_message("book.design", 9u, "no_receiver"),
                 "the event door.refused goes out here to ghost_b, but the folder has no part ghost_b");
}

static void t_a_child_without_a_child_line_is_a_finding(ctest_t *test) {
    core_str_t mid = edit(edit_first, designcheck_kit_mid_design(), "child door.entry.book\n", "");
    CHECK_EQ_U64(test, (uint64_t)run_three(designcheck_kit_root_design(), mid, designcheck_kit_leaf_design()), 1u);
    CHECK_EQ_U64(test, designcheck_kit_state.finding_count, 1u);
    CHECK_EQ_STR(test, designcheck_kit_message("book.design", 3u, "unlisted_child"),
                 "the name puts this part below door.entry, but no design has a child line for it");
    CHECK(test, !designcheck_write_tree(&designcheck_kit_state, &designcheck_kit_buf));
}

static void t_sentences_tell_the_cases_of_a_rule_apart(ctest_t *test) {
    static const char bare[] = "form 1\nkind design\nname lamp\ngoal Light.\none person yes\nin lamp.on from button\nrisk low ok\n";
    designcheck_input_file files[] = {{core_str_from_cstr("lamp.design"), core_str_from_cstr(bare)}};
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 1u), 1u);
    CHECK_EQ_STR(test, designcheck_kit_message("lamp.design", 3u, "empty"), "the part lamp has neither a module nor a child in this folder");
    CHECK_EQ_U64(test, (uint64_t)run_leaf("in door.scan from door.entry\n", "in door.scan from door\n"), 1u);
    CHECK_EQ_STR(test, designcheck_kit_message("book.design", 6u, "no_sender"),
                 "the event door.scan comes in here from door, which is neither the parent of door.entry.book nor a part beside it");
    CHECK_EQ_U64(test, (uint64_t)run_leaf("in door.scan from door.entry\n", "in door.scan from door.entry\nin door.ping from door.entry\n"), 1u);
    CHECK_EQ_STR(test, designcheck_kit_message("book.design", 7u, "no_sender"),
                 "the event door.ping comes in here from door.entry, but door.entry does not send it here");
    CHECK_EQ_U64(test, (uint64_t)run_leaf("out door.refused to record\n", "out door.refused to record\nout door.refused to door\n"), 1u);
    CHECK_EQ_STR(test, designcheck_kit_message("book.design", 8u, "no_receiver"),
                 "the event door.refused goes out here to door, which is neither the parent of door.entry.book nor a part beside it");
}

static void t_a_second_sender_names_the_first(ctest_t *test) {
    static const char beside[] =
        "form 1\nkind design\nname door.entry.desk\ngoal Ok.\none person yes\nin door.scan from door.entry\n"
        "out door.refused to record\nmodule systems/door/desk\nrisk low ok\n";
    core_str_t mid = edit(edit_first, designcheck_kit_mid_design(), "child door.entry.book\n", "child door.entry.book\nchild door.entry.desk\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), mid},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
        {core_str_from_cstr("desk.design"), core_str_from_cstr(beside)},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 4u), 1u);
    CHECK_EQ_U64(test, designcheck_kit_state.finding_count, 1u);
    CHECK_EQ_STR(test, designcheck_kit_message("desk.design", 7u, "second_sender"),
                 "the event door.refused is sent here, but door.entry.book sends it too");
}

static void put_counted(core_buf_t *into, const char *line, uint32_t index) {
    for (size_t place = 0; line[place] != '\0'; place++) {
        if (line[place] == '#') core_buf_put_u64(into, index);
        else core_buf_put_char(into, line[place]);
    }
}

static void put_file(uint32_t slot, const char *head, const char *line, uint32_t repeats) {
    core_buf_t into;
    (void)core_buf_init(&into, many_texts[slot], sizeof many_texts[slot]);
    core_buf_put_str(&into, core_str_from_cstr(head));
    for (uint32_t index = 1; index <= repeats; index++) put_counted(&into, line, index);
    (void)snprintf(many_names[slot], sizeof many_names[slot], "p%u.design", slot);
    many_files[slot] = (designcheck_input_file){core_str_from_cstr(many_names[slot]), core_buf_str(&into)};
}

static void check_not_shown(ctest_t *test, const char *plain, const char *json) {
    designcheck_kit_fresh_buf();
    CHECK(test, designcheck_write_plain(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK(test, designcheck_kit_contains("findings_not_shown") == (plain[0] != '\0'));
    CHECK(test, designcheck_kit_contains(plain));
    designcheck_kit_fresh_buf();
    CHECK(test, designcheck_write_json(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK(test, designcheck_kit_contains("not_shown") == (json[0] != '\0'));
    CHECK(test, designcheck_kit_contains(json));
}

static void t_more_than_64_findings_of_designfit_are_counted(ctest_t *test) {
    put_file(0u, "form 1\nkind design\nname p0\ngoal G.\none person yes\nin a.go from world\nchild p1\nrisk low ok\n", "", 0u);
    put_file(1u, "form 1\nkind design\nname p1\ngoal G.\none person yes\nin a.go from p0\nmodule systems/p\nrisk low ok\n",
             "out a.e# to ghost\n", 64u);
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(many_files, 2u), 1u);
    CHECK_EQ_U64(test, designcheck_kit_count_rule("no_receiver"), 64u);
    check_not_shown(test, "", "");
    put_file(1u, "form 1\nkind design\nname p1\ngoal G.\none person yes\nin a.go from p0\nin a.no from ghost\nmodule systems/p\nrisk low ok\n",
             "out a.e# to ghost\n", 64u);
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(many_files, 2u), 1u);
    CHECK_EQ_U64(test, designcheck_kit_state.finding_count, 64u);
    check_not_shown(test, "findings_not_shown: 1\n", "{\"not_shown\":1}\n");
}

static void t_more_than_256_findings_are_counted(ctest_t *test) {
    char head[160];
    for (uint32_t slot = 0; slot < 8u; slot++) {
        (void)snprintf(head, sizeof head, "form 1\nkind design\nname p%u\ngoal G.\none person yes\nin a.go from world\nmodule systems/p\n"
                       "risk low ok\nrule R1 One.\n", slot);
        put_file(slot, head, "example X# for R1\nwhen a.no one=1\nthen a.no one=1\n", 32u);
    }
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(many_files, 8u), 1u);
    CHECK_EQ_U64(test, designcheck_kit_state.finding_count, 256u);
    check_not_shown(test, "", "");
    put_file(8u, "form 1\nkind design\nname p8\ngoal G.\none person unknown not yet\nin a.go from world\nmodule systems/p\nrisk low ok\n", "", 0u);
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(many_files, 9u), 1u);
    check_not_shown(test, "findings_not_shown: 1\n", "{\"not_shown\":1}\n");
}

static void t_examples_that_get_stuck_or_are_unknown_name_their_line(ctest_t *test) {
    CHECK_EQ_U64(test, (uint64_t)run_leaf("on door.scan gives door.refused\n", ""), 1u);
    CHECK_EQ_U64(test, designcheck_kit_count_rule("path_stuck"), 3u);
    CHECK_EQ_STR(test, designcheck_kit_message("book.design", 17u, "path_stuck"), "example cannot reach an expected event");
    CHECK_EQ_U64(test, (uint64_t)run_leaf("then door.refused ticket=7\n", "then door.refused seat=7\n"), 1u);
    CHECK_EQ_U64(test, designcheck_kit_state.finding_count, 1u);
    CHECK_EQ_STR(test, designcheck_kit_message("book.design", 18u, "path_unknown"),
                 "example uses an event or field missing from the design");
}

static void t_a_module_that_no_example_passes_is_counted(ctest_t *test) {
    static const char beside[] =
        "form 1\nkind design\nname door.entry.lamp\ngoal Ok.\none person yes\nin door.light from door.entry\n"
        "module systems/door/lamp\nrisk low ok\n";
    core_str_t root = edit(edit_first, designcheck_kit_root_design(), "in door.scan from scanner\n",
                           "in door.scan from scanner\nin door.light from switch\n");
    core_str_t mid = edit(edit_second, designcheck_kit_mid_design(), "in door.scan from door\n", "in door.scan from door\nin door.light from door\n");
    mid = edit(edit_third, mid, "child door.entry.book\n", "child door.entry.book\nchild door.entry.lamp\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), root},
        {core_str_from_cstr("entry.design"), mid},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
        {core_str_from_cstr("lamp.design"), core_str_from_cstr(beside)},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 4u), 0u);
    CHECK_EQ_U64(test, designcheck_kit_state.summary.modules_without_example, 1u);
    CHECK(test, designcheck_write_plain(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK(test, designcheck_kit_contains("modules_without_example: 1\n"));
}

CTEST_SUITE("designcheck_rows",
            {"no_child_sends_names_the_line_that_no_child_serves", t_no_child_sends_names_the_line_that_no_child_serves},
            {"own_ancestor_names_the_child_line_of_the_circle", t_own_ancestor_names_the_child_line_of_the_circle},
            {"own_ancestor_names_a_child_line_in_another_file", t_own_ancestor_names_a_child_line_in_another_file},
            {"ring_names_the_line_that_closes_it", t_ring_names_the_line_that_closes_it},
            {"other_layout_names_the_line_with_the_other_fields", t_other_layout_names_the_line_with_the_other_fields},
            {"events_of_an_example_alone_are_not_counted", t_events_of_an_example_alone_are_not_counted},
            {"each_unknown_partner_is_a_finding", t_each_unknown_partner_is_a_finding},
            {"a_child_without_a_child_line_is_a_finding", t_a_child_without_a_child_line_is_a_finding},
            {"sentences_tell_the_cases_of_a_rule_apart", t_sentences_tell_the_cases_of_a_rule_apart},
            {"a_second_sender_names_the_first", t_a_second_sender_names_the_first},
            {"more_than_64_findings_of_designfit_are_counted", t_more_than_64_findings_of_designfit_are_counted},
            {"more_than_256_findings_are_counted", t_more_than_256_findings_are_counted},
            {"examples_that_get_stuck_or_are_unknown_name_their_line", t_examples_that_get_stuck_or_are_unknown_name_their_line},
            {"a_module_that_no_example_passes_is_counted", t_a_module_that_no_example_passes_is_counted})
