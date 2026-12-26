#include "ctest/ctest.h"
#include "lib/fmt/designform/tests/designform_kit.h"

static designform form;
static designform_refusal why;
static kit_text made;

typedef struct change {
    designform_kind kind;
    const char *old;
    const char *new;
} change;

static void refuses_text(ctest_t *test, core_str_t text, designform_refusal wanted) {
    CHECK(test, !designform_read(text, &form, &why));
    CHECK_EQ_U64(test, why.reason, wanted.reason);
    CHECK_EQ_U64(test, why.line, wanted.line);
    CHECK_EQ_U64(test, why.column, wanted.column);
    CHECK(test, form.kind == DESIGNFORM_NO_KIND && form.count == 0);
}

static void refuses(ctest_t *test, const char *text, designform_refusal wanted) {
    refuses_text(test, core_str_from_cstr(text), wanted);
}

static void refuses_change(ctest_t *test, change edit, designform_refusal wanted) {
    refuses_text(test, kit_changed(&made, edit.kind, edit.old, edit.new), wanted);
}

static void in_design(ctest_t *test, const char *old, const char *new, designform_refusal wanted) {
    refuses_change(test, (change){DESIGNFORM_DESIGN, old, new}, wanted);
}

static void t_an_unknown_word_is_refused(ctest_t *test) {
    in_design(test, "keeps 4096", "holds 4096", (designform_refusal){DESIGNFORM_UNKNOWN_WORD, 12, 1});
    in_design(test, "keeps 4096 tickets", "where here", (designform_refusal){DESIGNFORM_UNKNOWN_WORD, 12, 1});
    in_design(test, "keeps 4096 tickets", "form 1", (designform_refusal){DESIGNFORM_UNKNOWN_WORD, 12, 1});
    in_design(test, "never door", "forbidden door", (designform_refusal){DESIGNFORM_UNKNOWN_WORD, 27, 1});
    refuses(test, "from 1\nkind card\n", (designform_refusal){DESIGNFORM_UNKNOWN_WORD, 1, 1});
    refuses(test, "form 1\nname a\n", (designform_refusal){DESIGNFORM_UNKNOWN_WORD, 2, 1});
}

static void t_a_missing_argument_is_refused(ctest_t *test) {
    refuses_text(test, (core_str_t){NULL, 3}, (designform_refusal){DESIGNFORM_BAD_ARGUMENT, 0, 0});
    CHECK(test, !designform_read(core_str_from_cstr("form 1\n"), NULL, &why));
    CHECK_EQ_U64(test, why.reason, DESIGNFORM_BAD_ARGUMENT);
    CHECK(test, !designform_read(kit_example(DESIGNFORM_CARD), &form, NULL));
}

static void t_an_empty_text_is_refused(ctest_t *test) {
    refuses(test, "", (designform_refusal){DESIGNFORM_BAD_SIZE, 0, 0});
}

static void t_a_sign_that_nobody_sees_is_refused(ctest_t *test) {
    in_design(test, "limit 5 ms", "limit 5\tms", (designform_refusal){DESIGNFORM_BAD_BYTE, 13, 8});
    in_design(test, "limit 5 ms", "limit 5 ms\r", (designform_refusal){DESIGNFORM_BAD_BYTE, 13, 11});
    in_design(test, "limit 5 ms", "limit 5\x7Fms", (designform_refusal){DESIGNFORM_BAD_BYTE, 13, 8});
    in_design(test, "limit 5 ms", "limit \xC3(", (designform_refusal){DESIGNFORM_BAD_BYTE, 13, 7});
    in_design(test, "limit 5 ms", "limit 5 \xE2\x80\xAEms", (designform_refusal){DESIGNFORM_BAD_BYTE, 13, 9});
    CHECK(test, designform_read(kit_changed(&made, DESIGNFORM_DESIGN, "limit 5 ms", "limit \xC3\xA9 \xE2\x98\x80\xEF\xB8\x8F"), &form, &why));
}

static void t_a_space_too_many_is_refused(ctest_t *test) {
    in_design(test, "limit 5 ms", "limit  5 ms", (designform_refusal){DESIGNFORM_BAD_SPACE, 13, 7});
    in_design(test, "limit 5 ms", "limit 5 ms ", (designform_refusal){DESIGNFORM_BAD_SPACE, 13, 11});
    in_design(test, "limit 5 ms", " limit 5 ms", (designform_refusal){DESIGNFORM_BAD_SPACE, 13, 1});
    in_design(test, "limit 5 ms\n", "\n", (designform_refusal){DESIGNFORM_BAD_SPACE, 13, 1});
    in_design(test, "from door", " from door", (designform_refusal){DESIGNFORM_BAD_SPACE, 6, 14});
}

static void t_a_text_that_was_cut_is_refused(ctest_t *test) {
    core_str_t text = kit_example(DESIGNFORM_CARD);
    refuses_text(test, (core_str_t){text.ptr, text.len - 1u}, (designform_refusal){DESIGNFORM_CUT, 12, 22});
}

static void t_another_version_is_refused(ctest_t *test) {
    refuses(test, "form 2\nkind card\n", (designform_refusal){DESIGNFORM_BAD_VERSION, 1, 6});
    refuses(test, "form 11\nkind card\n", (designform_refusal){DESIGNFORM_BAD_VERSION, 1, 6});
}

static void t_an_unknown_kind_is_refused(ctest_t *test) {
    refuses(test, "form 1\nkind epic\n", (designform_refusal){DESIGNFORM_BAD_KIND, 2, 6});
    refuses(test, "form 1\nkind\n", (designform_refusal){DESIGNFORM_BAD_KIND, 2, 5});
}

static void t_a_line_with_another_shape_is_refused(ctest_t *test) {
    in_design(test, "scan from door", "scan to door", (designform_refusal){DESIGNFORM_BAD_SHAPE, 6, 14});
    in_design(test, "scan from door", "scan", (designform_refusal){DESIGNFORM_BAD_SHAPE, 6, 13});
    in_design(test, "scan from door", "scan from", (designform_refusal){DESIGNFORM_BAD_SHAPE, 6, 18});
    in_design(test, "scan from door", "scan from door now", (designform_refusal){DESIGNFORM_BAD_SHAPE, 6, 24});
    in_design(test, "skeleton", "skeleton yes", (designform_refusal){DESIGNFORM_BAD_SHAPE, 19, 10});
    in_design(test, "one person yes", "one person", (designform_refusal){DESIGNFORM_BAD_SHAPE, 5, 11});
}

static void t_a_bad_name_is_refused(ctest_t *test) {
    in_design(test, "from door", "from Door", (designform_refusal){DESIGNFORM_BAD_NAME, 6, 19});
    in_design(test, "from door", "from record", (designform_refusal){DESIGNFORM_BAD_NAME, 6, 19});
    in_design(test, "screen door.list", "screen none", (designform_refusal){DESIGNFORM_BAD_NAME, 17, 8});
    in_design(test, "screen door.list", "screen door..list", (designform_refusal){DESIGNFORM_BAD_NAME, 17, 8});
    in_design(test, "screen door.list", "screen door.", (designform_refusal){DESIGNFORM_BAD_NAME, 17, 8});
    in_design(test, "screen door.list", "screen door.7", (designform_refusal){DESIGNFORM_BAD_NAME, 17, 8});
    in_design(test, "let_in, door.refused", "let_in, Door", (designform_refusal){DESIGNFORM_BAD_NAME, 9, 33});
    in_design(test, "let_in, door.refused", "let_in,door.refused", (designform_refusal){DESIGNFORM_BAD_NAME, 9, 20});
    in_design(test, "let_in, door.refused", "let_in,", (designform_refusal){DESIGNFORM_BAD_NAME, 9, 20});
}

static void t_a_bad_number_is_refused(ctest_t *test) {
    in_design(test, "rule R2", "rule R0", (designform_refusal){DESIGNFORM_BAD_NUMBER, 22, 6});
    in_design(test, "rule R2", "rule 2", (designform_refusal){DESIGNFORM_BAD_NUMBER, 22, 6});
    in_design(test, "rule R2", "rule R", (designform_refusal){DESIGNFORM_BAD_NUMBER, 22, 6});
    in_design(test, "example X1", "example R1", (designform_refusal){DESIGNFORM_BAD_NUMBER, 23, 9});
    in_design(test, "for R1", "for X1", (designform_refusal){DESIGNFORM_BAD_NUMBER, 23, 16});
    refuses_change(test, (change){DESIGNFORM_SET, " 48211", " 048211"}, (designform_refusal){DESIGNFORM_BAD_NUMBER, 5, 91});
}

static void t_a_value_outside_the_list_is_refused(ctest_t *test) {
    in_design(test, "risk high", "risk middle", (designform_refusal){DESIGNFORM_BAD_VALUE, 16, 6});
    in_design(test, "person yes", "person maybe", (designform_refusal){DESIGNFORM_BAD_VALUE, 5, 12});
    refuses_change(test, (change){DESIGNFORM_ANALYSIS, "changes data", "changes colour"}, (designform_refusal){DESIGNFORM_BAD_VALUE, 9, 9});
    refuses_change(test, (change){DESIGNFORM_TREE, "screen no", "screen unknown"}, (designform_refusal){DESIGNFORM_BAD_VALUE, 7, 115});
}

static void t_a_bad_field_is_refused(ctest_t *test) {
    in_design(test, "then door.refused ticket=7 why=already_in", "then door.refused ticket=7 why", (designform_refusal){DESIGNFORM_BAD_FIELD, 26, 28});
    in_design(test, "why=already_in", "why=", (designform_refusal){DESIGNFORM_BAD_FIELD, 26, 28});
    in_design(test, "why=already_in", "why:already_in", (designform_refusal){DESIGNFORM_BAD_FIELD, 26, 28});
    in_design(test, "why=already_in", "a.b=1", (designform_refusal){DESIGNFORM_BAD_FIELD, 26, 28});
    in_design(test, "why:u8", "why=u8", (designform_refusal){DESIGNFORM_BAD_FIELD, 11, 37});
    in_design(test, "when door.scan ticket=7", "when door.scan", (designform_refusal){DESIGNFORM_BAD_FIELD, 25, 15});
    in_design(test, "draft ticket:u64\n", "draft\n", (designform_refusal){DESIGNFORM_BAD_FIELD, 10, 24});
}

static void t_a_bad_hash_is_refused(ctest_t *test) {
    refuses_change(test, (change){DESIGNFORM_RESULT, "from 51d2", "from 51D2"}, (designform_refusal){DESIGNFORM_BAD_HASH, 5, 6});
    refuses_change(test, (change){DESIGNFORM_RESULT, "from 51d2", "from 51d"}, (designform_refusal){DESIGNFORM_BAD_HASH, 5, 6});
    refuses_change(test, (change){DESIGNFORM_RESULT, "commit 4b1d", "commit 4b1"}, (designform_refusal){DESIGNFORM_BAD_HASH, 7, 8});
    refuses_change(test, (change){DESIGNFORM_RESULT, "from 51d251d251d251d251d251d2", "from "}, (designform_refusal){DESIGNFORM_BAD_HASH, 5, 6});
}

static void t_a_path_out_of_the_folder_is_refused(ctest_t *test) {
    static const char *const paths[] = {"/list", "../list", "a/../../list", "a/..", "./list", "a//list", "a/", "a\\list"};
    static const char *const folders[] = {"folder /a", "folder ../a", "folder a/../../b", "folder a/..", "folder ./a",
                                          "folder a//b", "folder a/", "folder a\\b"};
    for (size_t place = 0; place < sizeof paths / sizeof paths[0]; place++) {
        refuses_change(test, (change){DESIGNFORM_SET, "list/phone-dark.png", paths[place]}, (designform_refusal){DESIGNFORM_BAD_PATH, 5, 6});
    }
    for (size_t place = 0; place < sizeof folders / sizeof folders[0]; place++) {
        in_design(test, "folder systems/door/entry", folders[place], (designform_refusal){DESIGNFORM_BAD_PATH, 20, 8});
        refuses_change(test, (change){DESIGNFORM_ANALYSIS, "release step all", folders[place]}, (designform_refusal){DESIGNFORM_BAD_PATH, 13, 8});
    }
    in_design(test, "module systems", "module /systems", (designform_refusal){DESIGNFORM_BAD_PATH, 14, 8});
}

static void t_a_test_without_the_number_of_its_rule_is_refused(ctest_t *test) {
    static const char *const tests[] = {"checked a_ticket_goes_in_once", "checked r2_a_ticket", "checked r1_", "checked r1a_ticket",
                                        "checked r1_a ticket"};
    for (size_t place = 0; place < sizeof tests / sizeof tests[0]; place++) {
        refuses_change(test, (change){DESIGNFORM_RESULT, "checked r1_a_ticket_goes_in_once", tests[place]},
                       (designform_refusal){DESIGNFORM_BAD_TEST, 9, 17});
    }
}

static void t_a_no_for_one_person_needs_a_reason(ctest_t *test) {
    in_design(test, "person yes", "person no", (designform_refusal){DESIGNFORM_NO_TEXT, 5, 14});
    in_design(test, "person yes", "person unknown", (designform_refusal){DESIGNFORM_NO_TEXT, 5, 19});
    refuses_change(test, (change){DESIGNFORM_ANALYSIS, "person no the list of tickets is shared by all doors", "person no"},
                   (designform_refusal){DESIGNFORM_NO_TEXT, 11, 14});
    CHECK(test, designform_read(kit_changed(&made, DESIGNFORM_DESIGN, "person yes", "person unknown nobody has looked"), &form, &why));
}

static void t_a_rule_not_checked_without_a_reason_is_refused(ctest_t *test) {
    refuses_change(test, (change){DESIGNFORM_RESULT, "not checked the list of known tickets comes later", "not checked"},
                   (designform_refusal){DESIGNFORM_NO_TEXT, 10, 20});
    refuses_change(test, (change){DESIGNFORM_RESULT, "checked r1_a_ticket_goes_in_once", "checked"}, (designform_refusal){DESIGNFORM_NO_TEXT, 9, 16});
}

static void t_a_text_that_is_missing_is_refused(ctest_t *test) {
    in_design(test, "limit 5 ms", "limit", (designform_refusal){DESIGNFORM_NO_TEXT, 13, 6});
    in_design(test, "risk high two doors can scan the same ticket at once", "risk high", (designform_refusal){DESIGNFORM_NO_TEXT, 16, 10});
}

static void t_a_rule_number_twice_is_refused(ctest_t *test) {
    in_design(test, "rule R2", "rule R1", (designform_refusal){DESIGNFORM_TWICE, 22, 6});
    in_design(test, "example X1 for R1\n", "example X1 for R1\nwhen a b=1\nthen a b=1\nexample X1 for R2\n",
              (designform_refusal){DESIGNFORM_TWICE, 26, 9});
    refuses_change(test, (change){DESIGNFORM_RESULT, "rule R2", "rule R1"}, (designform_refusal){DESIGNFORM_TWICE, 10, 6});
}

static void t_a_name_twice_is_refused(ctest_t *test) {
    in_design(test, "out door.refused to record", "out door.let_in to door.list", (designform_refusal){DESIGNFORM_TWICE, 8, 5});
    CHECK(test, designform_read(kit_changed(&made, DESIGNFORM_DESIGN, "out door.refused", "out door.let_in"), &form, &why));
    in_design(test, "event door.refused", "event door.let_in", (designform_refusal){DESIGNFORM_TWICE, 11, 7});
    in_design(test, "then door.refused ticket=7 why", "then door.refused ticket=7 ticket", (designform_refusal){DESIGNFORM_TWICE, 26, 28});
    in_design(test, "limit 5 ms", "on door.scan gives a", (designform_refusal){DESIGNFORM_TWICE, 13, 4});
    in_design(test, "limit 5 ms\nmodule systems/door/entry", "child a\nchild a", (designform_refusal){DESIGNFORM_TWICE, 14, 7});
    in_design(test, "limit 5 ms", "screen a\nscreen a", (designform_refusal){DESIGNFORM_TWICE, 14, 8});
    refuses_change(test, (change){DESIGNFORM_SET, "phone-light", "phone-dark"}, (designform_refusal){DESIGNFORM_TWICE, 6, 6});
    refuses_change(test, (change){DESIGNFORM_ANALYSIS, "changes screen", "changes event"}, (designform_refusal){DESIGNFORM_TWICE, 6, 9});
}

static void t_a_folder_twice_is_refused(ctest_t *test) {
    in_design(test, "limit 5 ms", "folder a/b\nfolder a/b", (designform_refusal){DESIGNFORM_TWICE, 14, 8});
    refuses_change(test, (change){DESIGNFORM_ANALYSIS, "release step all", "folder a/b\nfolder a/b"}, (designform_refusal){DESIGNFORM_TWICE, 14, 8});
}

static void t_the_other_kinds_still_refuse_a_folder(ctest_t *test) {
    static const designform_kind kinds[] = {DESIGNFORM_CARD, DESIGNFORM_TREE, DESIGNFORM_SET, DESIGNFORM_RESULT};
    for (size_t place = 0; place < sizeof kinds / sizeof kinds[0]; place++) {
        refuses_change(test, (change){kinds[place], "goal ", "folder systems/door/entry\ngoal "}, (designform_refusal){DESIGNFORM_UNKNOWN_WORD, 4, 1});
    }
}

static void t_a_tree_names_every_part_once_and_its_parent_before_it(ctest_t *test) {
    refuses_change(test, (change){DESIGNFORM_TREE, "part door.entry", "part door"}, (designform_refusal){DESIGNFORM_TWICE, 8, 6});
    refuses_change(test, (change){DESIGNFORM_TREE, "parent door ", "parent door.list "}, (designform_refusal){DESIGNFORM_NO_PARENT, 8, 89});
    refuses_change(test, (change){DESIGNFORM_TREE, "parent door ", "parent door.entry "}, (designform_refusal){DESIGNFORM_NO_PARENT, 8, 89});
    refuses_change(test, (change){DESIGNFORM_TREE, "parent none", "parent door.entry"}, (designform_refusal){DESIGNFORM_NO_PARENT, 7, 83});
    refuses_change(test, (change){DESIGNFORM_TREE, "parent door ", "parent none "}, (designform_refusal){DESIGNFORM_NO_PARENT, 8, 89});
}

static void t_an_example_for_a_missing_rule_is_refused(ctest_t *test) {
    in_design(test, "for R1", "for R3", (designform_refusal){DESIGNFORM_NO_RULE, 23, 16});
}

static void t_an_event_without_its_example_is_refused(ctest_t *test) {
    in_design(test, "limit 5 ms", "given a b=1", (designform_refusal){DESIGNFORM_OUT_OF_PLACE, 13, 1});
    in_design(test, "for R1\n", "for R1\nlimit 5 ms\n", (designform_refusal){DESIGNFORM_OUT_OF_PLACE, 25, 1});
    refuses(test, "form 1\nkind card\ngiven a b=1\n", (designform_refusal){DESIGNFORM_OUT_OF_PLACE, 3, 1});
}

static void t_children_and_a_module_exclude_each_other(ctest_t *test) {
    in_design(test, "outside the", "child a\noutside the", (designform_refusal){DESIGNFORM_OUT_OF_PLACE, 15, 1});
    in_design(test, "limit 5 ms", "child a", (designform_refusal){DESIGNFORM_OUT_OF_PLACE, 14, 1});
}

static void t_an_example_needs_an_event_now_and_one_expected(ctest_t *test) {
    in_design(test, "when door.scan", "given door.scan", (designform_refusal){DESIGNFORM_MISSING, 23, 1});
    refuses_change(test, (change){DESIGNFORM_CARD, "then door.sound", "given door.sound"}, (designform_refusal){DESIGNFORM_MISSING, 6, 1});
    in_design(test, "given door.let_in", "when door.let_in", (designform_refusal){DESIGNFORM_TOO_MANY, 25, 1});
    CHECK(test, designform_read(kit_changed(&made, DESIGNFORM_CARD, "then door.sound", "never door.sound"), &form, &why));
}

static void t_a_line_that_is_missing_is_refused(ctest_t *test) {
    static const struct {
        designform_kind kind;
        const char *line;
        uint32_t end;
    } rows[] = {
        {DESIGNFORM_CARD, "name door.sound\n", 12},
        {DESIGNFORM_CARD, "goal The door makes a sound when a ticket is refused.\n", 12},
        {DESIGNFORM_ANALYSIS, "changes money no\n", 19},
        {DESIGNFORM_ANALYSIS, "seen outside no\n", 19},
        {DESIGNFORM_ANALYSIS, "one person no the list of tickets is shared by all doors\n", 19},
        {DESIGNFORM_DESIGN, "one person yes\n", 27},
        {DESIGNFORM_DESIGN, "risk high two doors can scan the same ticket at once\n", 27},
        {DESIGNFORM_TREE, "one person no the list of tickets is shared by all doors\n", 8},
        {DESIGNFORM_TREE, "from 3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c\n", 8},
        {DESIGNFORM_RESULT, "from 51d251d251d251d251d251d251d251d251d251d251d251d251d251d251d251d2\n", 10},
        {DESIGNFORM_RESULT, "app door\n", 10},
        {DESIGNFORM_RESULT, "commit 4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d\n", 10},
        {DESIGNFORM_RESULT, "tree 9e029e029e029e029e029e029e029e029e029e02\n", 10},
    };
    for (size_t place = 0; place < sizeof rows / sizeof rows[0]; place++) {
        refuses_change(test, (change){rows[place].kind, rows[place].line, ""}, (designform_refusal){DESIGNFORM_MISSING, rows[place].end, 1});
    }
    refuses(test, "form 1\n", (designform_refusal){DESIGNFORM_MISSING, 2, 1});
}

static void t_a_tree_without_a_part_is_refused(ctest_t *test) {
    refuses(test, "form 1\nkind tree\nname a\ngoal b\none person yes\nfrom 3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c\n",
            (designform_refusal){DESIGNFORM_MISSING, 7, 1});
}

CTEST_SUITE("designform_refusal", {"an_unknown_word_is_refused", t_an_unknown_word_is_refused},
            {"a_missing_argument_is_refused", t_a_missing_argument_is_refused},
            {"an_empty_text_is_refused", t_an_empty_text_is_refused},
            {"a_sign_that_nobody_sees_is_refused", t_a_sign_that_nobody_sees_is_refused},
            {"a_space_too_many_is_refused", t_a_space_too_many_is_refused},
            {"a_text_that_was_cut_is_refused", t_a_text_that_was_cut_is_refused},
            {"another_version_is_refused", t_another_version_is_refused},
            {"an_unknown_kind_is_refused", t_an_unknown_kind_is_refused},
            {"a_line_with_another_shape_is_refused", t_a_line_with_another_shape_is_refused},
            {"a_bad_name_is_refused", t_a_bad_name_is_refused},
            {"a_bad_number_is_refused", t_a_bad_number_is_refused},
            {"a_value_outside_the_list_is_refused", t_a_value_outside_the_list_is_refused},
            {"a_bad_field_is_refused", t_a_bad_field_is_refused},
            {"a_bad_hash_is_refused", t_a_bad_hash_is_refused},
            {"a_path_out_of_the_folder_is_refused", t_a_path_out_of_the_folder_is_refused},
            {"a_test_without_the_number_of_its_rule_is_refused", t_a_test_without_the_number_of_its_rule_is_refused},
            {"a_no_for_one_person_needs_a_reason", t_a_no_for_one_person_needs_a_reason},
            {"a_rule_not_checked_without_a_reason_is_refused", t_a_rule_not_checked_without_a_reason_is_refused},
            {"a_text_that_is_missing_is_refused", t_a_text_that_is_missing_is_refused},
            {"a_rule_number_twice_is_refused", t_a_rule_number_twice_is_refused},
            {"a_name_twice_is_refused", t_a_name_twice_is_refused},
            {"a_folder_twice_is_refused", t_a_folder_twice_is_refused},
            {"the_other_kinds_still_refuse_a_folder", t_the_other_kinds_still_refuse_a_folder},
            {"a_tree_names_every_part_once_and_its_parent_before_it", t_a_tree_names_every_part_once_and_its_parent_before_it},
            {"an_example_for_a_missing_rule_is_refused", t_an_example_for_a_missing_rule_is_refused},
            {"an_event_without_its_example_is_refused", t_an_event_without_its_example_is_refused},
            {"children_and_a_module_exclude_each_other", t_children_and_a_module_exclude_each_other},
            {"an_example_needs_an_event_now_and_one_expected", t_an_example_needs_an_event_now_and_one_expected},
            {"a_line_that_is_missing_is_refused", t_a_line_that_is_missing_is_refused},
            {"a_tree_without_a_part_is_refused", t_a_tree_without_a_part_is_refused})
