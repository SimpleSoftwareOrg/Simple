#include <stddef.h>

#include "ctest/ctest.h"
#include "tools/whatships/tests/whatships_kit.h"

enum { MANY = WHATSHIPS_FOLDERS + 1, ROWS_BYTES = 32768 };

static const relclass_handler all_equal[] = {{.ran = 5, .same = 5, .known = true}};
static relclass_facts facts;

static relclass_answer judged(const whatships_change *change, bool is_filled) {
    whatships_facts(change, &facts);
    if (is_filled) {
        facts.handlers = (relclass_handlers){.rows = all_equal, .count = 1, .changed = 1, .known = true};
        facts.kinds.known = true;
        facts.result = RELCLASS_RESULT_MAY_GO;
        facts.state = RELCLASS_STATE_NO_SWITCH;
    }
    return relclass_judge(&facts);
}

static void t_an_invented_change_gets_its_class(ctest_t *test) {
    const whatships_change *change = whatships_kit_change("app demo a\nroom 1\npart tally systems/demo_tally/counts/counter:counter 1\n",
                                                          "app demo b\nroom 1\npart tally systems/demo_tally/counts/counter:counter 2\n");
    CHECK(test, change != NULL);
    if (change == NULL) return;
    CHECK_EQ_I64(test, judged(change, true).letter, RELCLASS_A);
    CHECK_EQ_U64(test, judged(change, true).reasons, RELCLASS_ALL_EQUAL);
    CHECK_EQ_I64(test, judged(change, false).letter, RELCLASS_D);
    CHECK_EQ_U64(test, judged(change, false).reasons,
                 RELCLASS_HANDLERS_NOT_KNOWN | RELCLASS_KINDS_NOT_KNOWN | RELCLASS_CHECK_NOT_KNOWN | RELCLASS_SWITCH_NOT_KNOWN);
}

static void t_a_folder_that_moves_money_is_class_d(ctest_t *test) {
    const whatships_change *change = whatships_kit_change("app club a\nroom 1\npart money systems/money/bank/payreq:payreq 1\n",
                                                          "app club b\nroom 1\npart money systems/money/bank/payreq:payreq 2\n");
    CHECK(test, change != NULL);
    if (change == NULL) return;
    CHECK_EQ_I64(test, judged(change, true).letter, RELCLASS_D);
    CHECK_EQ_U64(test, judged(change, true).reasons, RELCLASS_PAYMENT);
}

static void t_a_package_below_viva_keeps_payment(ctest_t *test) {
    const whatships_change *change = whatships_kit_change("app club a\nroom 1\npart outside systems/outside/viva/viva_parse:viva_parse 1\n",
                                                          "app club b\nroom 1\npart outside systems/outside/viva/viva_parse:viva_parse 2\n");
    CHECK(test, change != NULL);
    if (change == NULL) return;
    CHECK_EQ_U64(test, change->marks[0].marks, RELCLASS_PAYMENT | RELCLASS_OUTSIDE);
    CHECK(test, change->marks[0].known);
    CHECK_EQ_I64(test, judged(change, true).letter, RELCLASS_D);
    CHECK_EQ_U64(test, judged(change, true).reasons, RELCLASS_PAYMENT | RELCLASS_OUTSIDE);
}

static void t_the_same_program_is_class_a(ctest_t *test) {
    const whatships_change *change = whatships_kit_change("app demo a\nroom 1\n", "app demo a\nroom 1\n");
    CHECK(test, change != NULL);
    if (change == NULL) return;
    CHECK_EQ_I64(test, judged(change, false).letter, RELCLASS_A);
    CHECK_EQ_U64(test, judged(change, false).reasons, RELCLASS_SAME_PROGRAM);
}

static void t_a_folder_without_a_row_is_not_known(ctest_t *test) {
    const whatships_change *change = whatships_kit_change("app demo a\nroom 1\n", "app demo b\nroom 1\npart - lib/new/thing:thing 1\n");
    CHECK(test, change != NULL);
    if (change == NULL) return;
    CHECK_EQ_U64(test, judged(change, true).reasons, RELCLASS_FOLDERS_NOT_KNOWN);
    CHECK_EQ_I64(test, judged(change, true).letter, RELCLASS_D);
}

static void t_the_longest_row_of_the_table_counts(ctest_t *test) {
    const whatships_mark table[] = {{"lib/one/two", 8}, {"lib/one", 4}, {"lib/", 1}, {"lib/one/", 2}};
    CHECK_EQ_U64(test, whatships_marks_of(table, 4, core_str_from_cstr("lib/other")).marks, 1);
    CHECK_EQ_U64(test, whatships_marks_of(table, 4, core_str_from_cstr("lib/one")).marks, 4);
    CHECK_EQ_U64(test, whatships_marks_of(table, 4, core_str_from_cstr("lib/one/two")).marks, 8);
    CHECK_EQ_U64(test, whatships_marks_of(table, 4, core_str_from_cstr("lib/one/twofold")).marks, 2);
    CHECK_EQ_U64(test, whatships_marks_of(table, 4, core_str_from_cstr("lib/onefold")).marks, 1);
    CHECK(test, !whatships_marks_of(table, 4, core_str_from_cstr("library/one")).known);
}

static void t_a_module_is_told_by_its_folder(ctest_t *test) {
    CHECK(test, whatships_is_module(core_str_from_cstr("systems/demo_tally/counts/counter")));
    CHECK(test, whatships_is_module(core_str_from_cstr("lib/mod/hooks")));
    CHECK(test, whatships_is_module(core_str_from_cstr("lib/mod/consentbook/consentgiven")));
    CHECK(test, !whatships_is_module(core_str_from_cstr("systems/demo_tally/counts/catalog")));
    CHECK(test, !whatships_is_module(core_str_from_cstr("lib/mod/hooks/catalog")));
    CHECK(test, !whatships_is_module(core_str_from_cstr("systems/demo_tally/counts")));
    CHECK(test, !whatships_is_module(core_str_from_cstr("lib/ds/relclass")));
}

static void t_more_folders_than_rows_are_a_list_that_was_cut(ctest_t *test) {
    static char bytes[ROWS_BYTES];
    const whatships_change *change;
    core_buf_t rows;
    CHECK(test, core_buf_init(&rows, bytes, sizeof bytes));
    core_buf_put_str(&rows, core_str_from_cstr("app demo b\nroom 1\n"));
    for (uint32_t index = 0; index < MANY; index++) {
        core_buf_put_str(&rows, core_str_from_cstr("part - lib/base/n"));
        core_buf_put_u64(&rows, 1000u + index);
        core_buf_put_str(&rows, core_str_from_cstr(":n 1\n"));
    }
    change = whatships_kit_change("app demo a\nroom 1\n", bytes);
    CHECK(test, change != NULL);
    if (change == NULL) return;
    CHECK_EQ_U64(test, change->folder_count, 512);
    CHECK_EQ_U64(test, change->folders_changed, 513);
    CHECK_EQ_U64(test, judged(change, false).reasons & RELCLASS_FOLDERS_NOT_KNOWN, RELCLASS_FOLDERS_NOT_KNOWN);
    CHECK(test, !facts.handlers.known);
}

CTEST_SUITE("whatships_facts",
            {"an_invented_change_gets_its_class", t_an_invented_change_gets_its_class},
            {"a_folder_that_moves_money_is_class_d", t_a_folder_that_moves_money_is_class_d},
            {"a_package_below_viva_keeps_payment", t_a_package_below_viva_keeps_payment},
            {"the_same_program_is_class_a", t_the_same_program_is_class_a},
            {"a_folder_without_a_row_is_not_known", t_a_folder_without_a_row_is_not_known},
            {"the_longest_row_of_the_table_counts", t_the_longest_row_of_the_table_counts},
            {"a_module_is_told_by_its_folder", t_a_module_is_told_by_its_folder},
            {"more_folders_than_rows_are_a_list_that_was_cut", t_more_folders_than_rows_are_a_list_that_was_cut})
