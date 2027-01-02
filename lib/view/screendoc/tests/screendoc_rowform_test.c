#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { ROWFORM_COLS = 9, ROWFORM_BIG_COLS = 14, ROWFORM_FIELDS_MAX = 32, ROWFORM_LAST = 31, ROWFORM_BYTES = 16384, ROWFORM_CHOICE_BYTES = 1024 };

static const rows_field rowform_columns[ROWFORM_COLS] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Id", .fact = "Row id"},
    {.name = "name", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Name"},
    {.name = "note", .shape = 1, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_WORDS, .field_bytes = 24, .label = "Note"},
    {.name = "amount", .shape = 1, .key = 4, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_MONEY, .label = "Amount", .fact = "Amount"},
    {.name = "kind", .shape = 1, .key = 5, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_CHOICE, .label = "Kind", .fact = "Kind", .states = "cash card"},
    {.name = "paid", .shape = 1, .key = 6, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_YES, .label = "Paid"},
    {.name = "count", .shape = 1, .key = 7, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_NUMBER, .label = "Count", .fact = "Count"},
    {.name = "day", .shape = 1, .key = 8, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Day", .fact = "Day"},
    {.name = "sub_note", .shape = 2, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_WORDS, .field_bytes = 10, .label = "Sub note"},
};
static const rows_list rowform_lists[] = {{.name = "subs", .shape = 2, .parent = 1}};
static const rows_table rowform_table = {.columns = rowform_columns, .lists = rowform_lists, .shape = 1, .column_count = ROWFORM_COLS, .list_count = 1};
static const rows_field rowform_no_id_cols[] = {
    {.name = "note", .shape = 1, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_WORDS, .field_bytes = 10, .label = "Note"},
};
static const rows_table rowform_no_id_table = {.columns = rowform_no_id_cols, .shape = 1, .column_count = 1};
static const rows_field rowform_no_edit_cols[] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Id", .fact = "Row id"},
    {.name = "name", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
};
static const rows_table rowform_no_edit_table = {.columns = rowform_no_edit_cols, .shape = 1, .column_count = 2};
static const rows_field rowform_big_words_cols[] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Id", .fact = "Row id"},
    {.name = "note", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_WORDS, .field_bytes = 400, .label = "Note"},
};
static const rows_table rowform_big_words_table = {.columns = rowform_big_words_cols, .shape = 1, .column_count = 2};
static const rows_field rowform_thirteen_cols[ROWFORM_BIG_COLS] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Id", .fact = "Id"},
    {.name = "c1", .shape = 1, .key = 2, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c2", .shape = 1, .key = 3, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c3", .shape = 1, .key = 4, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c4", .shape = 1, .key = 5, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c5", .shape = 1, .key = 6, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c6", .shape = 1, .key = 7, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c7", .shape = 1, .key = 8, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c8", .shape = 1, .key = 9, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c9", .shape = 1, .key = 10, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 1, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c10", .shape = 1, .key = 11, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 1, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c11", .shape = 1, .key = 12, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 1, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c12", .shape = 1, .key = 13, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 1, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c13", .shape = 1, .key = 14, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 1, .field = ROWS_FIELD_YES, .label = "C"},
};
static const rows_table rowform_thirteen_table = {.columns = rowform_thirteen_cols, .shape = 1, .column_count = ROWFORM_BIG_COLS};

static const rows_field rowform_nested_cols[] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Id", .fact = "Id"},
    {.name = "name", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Name"},
    {.name = "id", .shape = 2, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Id", .fact = "Id"},
    {.name = "note", .shape = 2, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .field = ROWS_FIELD_WORDS, .field_bytes = 12, .label = "Note"},
    {.name = "sub_note", .shape = 3, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .field = ROWS_FIELD_WORDS, .field_bytes = 10, .label = "Deep"},
    {.name = "plain", .shape = 4, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Plain"},
    {.name = "note", .shape = 5, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .field = ROWS_FIELD_WORDS, .field_bytes = 10, .label = "No id"},
    {.name = "id", .shape = 6, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Id", .fact = "Id"},
    {.name = "note", .shape = 6, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .field = ROWS_FIELD_WORDS, .field_bytes = 140, .label = "Big"},
    {.name = "id", .shape = 7, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Id", .fact = "Id"},
    {.name = "note", .shape = 7, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .field = ROWS_FIELD_WORDS, .field_bytes = 140, .label = "Capped"},
};
static const rows_list rowform_nested_lists[] = {
    {.name = "subs", .shape = 2, .parent = 1},
    {.name = "deep", .shape = 3, .parent = 2},
    {.name = "noedit", .shape = 4, .parent = 1},
    {.name = "noid", .shape = 5, .parent = 1},
    {.name = "big", .shape = 6, .parent = 1},
    {.name = "capped", .shape = 7, .parent = 1, .row_limit = 8},
};
static const rows_table rowform_nested_table = {
    .columns = rowform_nested_cols, .lists = rowform_nested_lists, .shape = 1,
    .column_count = sizeof rowform_nested_cols / sizeof rowform_nested_cols[0],
    .list_count = sizeof rowform_nested_lists / sizeof rowform_nested_lists[0],
};

static const rows_field rowform_nested_many_cols[ROWFORM_BIG_COLS + 2] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Id", .fact = "Id"},
    {.name = "id", .shape = 2, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Id", .fact = "Id"},
    {.name = "c1", .shape = 2, .key = 2, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c2", .shape = 2, .key = 3, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c3", .shape = 2, .key = 4, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c4", .shape = 2, .key = 5, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c5", .shape = 2, .key = 6, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c6", .shape = 2, .key = 7, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c7", .shape = 2, .key = 8, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c8", .shape = 2, .key = 9, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c9", .shape = 2, .key = 10, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 3, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c10", .shape = 2, .key = 11, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 3, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c11", .shape = 2, .key = 12, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 3, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c12", .shape = 2, .key = 13, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 3, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c13", .shape = 2, .key = 14, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 3, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c14", .shape = 2, .key = 15, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 3, .field = ROWS_FIELD_YES, .label = "C"},
};
static const rows_list rowform_nested_many_lists[] = {{.name = "subs", .shape = 2, .parent = 1}};
static const rows_table rowform_nested_many_table = {
    .columns = rowform_nested_many_cols, .lists = rowform_nested_many_lists, .shape = 1,
    .column_count = ROWFORM_BIG_COLS + 2, .list_count = 1,
};

static const rows_field rowform_other_big_cols[] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Id", .fact = "Row id"},
    {.name = "other_note", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_WORDS, .field_bytes = 400, .label = "Other"},
};
static const rows_table rowform_other_big_table = {.columns = rowform_other_big_cols, .shape = 1, .column_count = 2};
static const rows_field rowform_signin_cols[] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Id", .fact = "Row id"},
    {.name = "note", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_WORDS, .field_bytes = 20, .label = "Note"},
    {.name = "secret_note", .shape = 1, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_SIGNIN,
     .field = ROWS_FIELD_WORDS, .field_bytes = 20, .label = "Secret"},
    {.name = "signin_id", .shape = 1, .key = 4, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_SIGNIN,
     .label = "Sign in"},
};
static const rows_table rowform_signin_table = {.columns = rowform_signin_cols, .shape = 1, .column_count = 4};
static const rows_field rowform_disp_cols[] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Id", .fact = "Row id"},
    {.name = "desc", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Desc"},
    {.name = "paid", .shape = 1, .key = 3, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_YES, .label = "Paid"},
};
static const rows_table rowform_disp_table = {.columns = rowform_disp_cols, .shape = 1, .column_count = 3};

static const screendoc_read rowform_reads[] = {
    {.name = "shop.rows", .table = &rowform_table, .says = "name"},
    {.name = "shop.noid", .table = &rowform_no_id_table, .says = "note"},
    {.name = "shop.noedit", .table = &rowform_no_edit_table, .says = "name"},
    {.name = "shop.big", .table = &rowform_big_words_table, .says = "note"},
    {.name = "shop.thirteen", .table = &rowform_thirteen_table, .says = "c1"},
    {.name = "shop.nested", .table = &rowform_nested_table, .says = "name"},
    {.name = "shop.nestedmany", .table = &rowform_nested_many_table, .says = "id"},
    {.name = "shop.otherbig", .table = &rowform_other_big_table, .says = "other_note"},
    {.name = "shop.signin", .table = &rowform_signin_table, .says = "note"},
};
static const char *const rowform_takes[] = {"rows", "tag"};
static const char *const rowform_two_takes[] = {"first", "second", "tag"};
static const char *const rowform_id_takes[] = {"item"};
static const screendoc_press rowform_presses[] = {
    {.name = "shop.save_rows", .takes = rowform_takes, .word = "Save rows", .take_count = 1, .may_count = 1, .lists = 1, .fields = true},
    {.name = "shop.save_two", .takes = rowform_two_takes, .word = "Save two", .take_count = 2, .may_count = 1, .lists = 3, .fields = true},
    {.name = "shop.pick", .takes = rowform_id_takes, .word = "Pick", .take_count = 1, .ids = 1, .fields = true},
};
static const screendoc_rules rowform_rules = {
    .reads = rowform_reads, .presses = rowform_presses, .read_count = 9, .press_count = 3, .moves = true};

static const char rowform_parts[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\",\"save\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Row\",\"children\":[\"note\",\"amount\",\"kind\",\"paid\",\"count\"]},"
    "{\"id\":\"note\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"note\"}},"
    "{\"id\":\"amount\",\"component\":\"MoneyInput\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
    "\"currency\":\"EUR\",\"value\":{\"@path\":\"amount\"}},"
    "{\"id\":\"kind\",\"component\":\"Select\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
    "\"value\":{\"@path\":\"kind\"},\"children\":[\"opt_a\",\"opt_b\"]},"
    "{\"id\":\"opt_a\",\"component\":\"SelectOption\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"label\":\"Cash\",\"value\":\"cash\"},"
    "{\"id\":\"opt_b\",\"component\":\"SelectOption\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"label\":\"Card\",\"value\":\"card\"},"
    "{\"id\":\"paid\",\"component\":\"CheckBox\",\"label\":\"Paid\",\"value\":{\"@path\":\"paid\"}},"
    "{\"id\":\"count\",\"component\":\"TextField\",\"variant\":\"number\",\"label\":\"Count\",\"value\":{\"@path\":\"count\"}},"
    "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
    "\"context\":{\"rows\":{\"@path\":\"/items/rows\"}}}}},"
    "{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}";

static const char *rowform_check(const char *sources, const char *parts) {
    return screendoc_kit_judged(&rowform_rules, screendoc_kit_small(sources, parts), "today");
}

static void t_all_four_row_inputs_and_list_button_pass(ctest_t *test) {
    CHECK(test, screendoc_rules_sound(&rowform_rules));
    CHECK_EQ_STR(test, rowform_check("\"items\":{\"read\":\"shop.rows\",\"rows\":10}", rowform_parts), "");
}

static void t_row_input_refusals(ctest_t *test) {
    const char *src = "\"items\":{\"read\":\"shop.rows\",\"rows\":10}";
    CHECK(test, screendoc_kit_holds(rowform_check(src, screendoc_kit_edited(rowform_parts, (screendoc_kit_edit){
                                                        "\"value\":{\"@path\":\"note\"}", "\"value\":{\"@path\":\"name\"}"})),
                                    "not marked as a field column"));
    CHECK(test, screendoc_kit_holds(rowform_check(src, screendoc_kit_edited(rowform_parts, (screendoc_kit_edit){
                                                        "\"value\":{\"@path\":\"note\"}", "\"value\":{\"@path\":\"/form/note\"}"})),
                                    "every row would write the same field"));
    CHECK(test, screendoc_kit_holds(rowform_check(src, screendoc_kit_edited(rowform_parts, (screendoc_kit_edit){
                                                        "\"value\":{\"@path\":\"note\"}", "\"value\":{\"@path\":\"/items/rows\"}"})),
                                    "relative path"));
    CHECK(test, screendoc_kit_holds(rowform_check(src, screendoc_kit_edited(rowform_parts, (screendoc_kit_edit){
                                                        "\"value\":{\"@path\":\"note\"}", "\"value\":{\"@path\":\"amount\"}"})),
                                    "does not match the kind"));
    CHECK(test, screendoc_kit_holds(rowform_check(src, screendoc_kit_edited(rowform_parts, (screendoc_kit_edit){
                                                        "\"variant\":\"number\",\"label\":\"Count\"", "\"label\":\"Count\""})),
                                    "does not match the kind"));
    CHECK(test, screendoc_kit_holds(rowform_check(src, screendoc_kit_edited(rowform_parts, (screendoc_kit_edit){
                                                        "\"value\":\"card\"", "\"value\":\"other\""})),
                                    "SelectOption value"));
    CHECK(test, screendoc_kit_holds(rowform_check(src, screendoc_kit_edited(rowform_parts, (screendoc_kit_edit){
                                                        "{\"id\":\"paid\",\"component\":\"CheckBox\",\"label\":\"Paid\",\"value\":{\"@path\":\"paid\"}}",
                                                        "{\"id\":\"paid\",\"component\":\"DateTimeInput\",\"label\":\"Day\",\"value\":{\"@path\":\"day\"}}"})),
                                    "every row would write the same field"));
}

static void t_nested_input_and_missing_id_are_refused(ctest_t *test) {
    static const char nested[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
        "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"row\"}},"
        "{\"id\":\"row\",\"component\":\"Column\",\"children\":{\"path\":\"subs\",\"componentId\":\"sub\"}},"
        "{\"id\":\"sub\",\"component\":\"TextField\",\"label\":\"Sub\",\"value\":{\"@path\":\"sub_note\"}}";
    static const char no_id[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
        "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"note\"}},"
        "{\"id\":\"note\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"note\"}}";
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.rows\",\"rows\":2}", nested), "nested list"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.noid\",\"rows\":2}", no_id), "without an \"id\""));
}

static void t_list_button_refusals(ctest_t *test) {
    static const char bad_path[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"save\"]},"
        "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
        "\"context\":{\"rows\":{\"@path\":\"/items/none\"}}}}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}";
    static const char other_src[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"save\"]},"
        "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
        "\"context\":{\"rows\":{\"@path\":\"/other/rows\"}}}}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}";
    static const char in_row[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
        "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"save\"}},"
        "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
        "\"context\":{\"rows\":{\"@path\":\"/items/rows\"}}}}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}";
    static const char literal[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"save\"]},"
        "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
        "\"context\":{\"rows\":\"x\"}}}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}";
    static const char plain[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"save\"]},"
        "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
        "\"context\":{\"rows\":{\"@path\":\"/items/rows\"}}}}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}";
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.rows\",\"rows\":2}", bad_path), "/<source>/rows"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.rows\",\"rows\":2}", other_src), "no source \"other\""));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.rows\",\"rows\":2}", in_row), "stands outside the rows"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.rows\",\"rows\":2}", literal), "must be an object"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.noedit\",\"rows\":2}", plain), "no columns marked as fields"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.thirteen\",\"rows\":2}", plain), "more than 12 field columns"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.noid\",\"rows\":2}", plain), "no \"id\" column"));
}

static void t_payload_limit_and_list_rules_sound(ctest_t *test) {
    static const char big_doc[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\",\"save\"]},"
        "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"note\"}},"
        "{\"id\":\"note\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"note\"}},"
        "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
        "\"context\":{\"rows\":{\"@path\":\"/items/rows\"}}}}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}";
    CHECK_EQ_STR(test, rowform_check("\"items\":{\"read\":\"shop.big\",\"rows\":6}", big_doc), "");
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.big\",\"rows\":7}", big_doc), "more than 16384 bytes"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.big\",\"rows\":20}", big_doc), "more than 16384 bytes"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.big\"}", big_doc), "more than 16384 bytes"));
    screendoc_press press = rowform_presses[0];
    screendoc_rules rules = rowform_rules;
    rules.presses = &press;
    press.money = 1;
    CHECK(test, !screendoc_rules_sound(&rules));
    press = rowform_presses[0];
    press.days = 1;
    CHECK(test, !screendoc_rules_sound(&rules));
    press = rowform_presses[0];
    press.ids = 1;
    CHECK(test, !screendoc_rules_sound(&rules));
    press = rowform_presses[0];
    press.lists = 1u << 2;
    CHECK(test, !screendoc_rules_sound(&rules));
    press = (screendoc_press){.name = "shop.open", .takes = rowform_takes, .shown = "rows", .take_count = 1, .lists = 1};
    CHECK(test, !screendoc_rules_sound(&rules));
}

static void t_own_row_list_button_and_nested_input_pass(ctest_t *test) {
    static const char doc[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
        "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"row\"}},"
        "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"subs\",\"save\"]},"
        "{\"id\":\"subs\",\"component\":\"Column\",\"children\":{\"path\":\"subs\",\"componentId\":\"sub\"}},"
        "{\"id\":\"sub\",\"component\":\"TextField\",\"label\":\"Sub\",\"value\":{\"@path\":\"note\"}},"
        "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
        "\"context\":{\"rows\":{\"@path\":\"subs\"}}}}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}";
    CHECK_EQ_STR(test, rowform_check("\"items\":{\"read\":\"shop.nested\",\"rows\":1}", doc), "");
}

static const char rowform_ref_deep[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"subs\",\"save\"]},"
    "{\"id\":\"subs\",\"component\":\"Column\",\"children\":{\"path\":\"subs\",\"componentId\":\"sub\"}},"
    "{\"id\":\"sub\",\"component\":\"Column\",\"children\":{\"path\":\"deep\",\"componentId\":\"leaf\"}},"
    "{\"id\":\"leaf\",\"component\":\"TextField\",\"label\":\"Deep\",\"value\":{\"@path\":\"sub_note\"}},"
    "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
    "\"context\":{\"rows\":{\"@path\":\"subs\"}}}}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}";
static const char rowform_ref_btn_in_sub[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"subs\"]},"
    "{\"id\":\"subs\",\"component\":\"Column\",\"children\":{\"path\":\"subs\",\"componentId\":\"save\"}},"
    "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
    "\"context\":{\"rows\":{\"@path\":\"subs\"}}}}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}";
static const char rowform_ref_top_path[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"save\"}},"
    "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
    "\"context\":{\"rows\":{\"@path\":\"/items/rows\"}}}}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}";
static const char rowform_ref_col_not_list[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"save\"}},"
    "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
    "\"context\":{\"rows\":{\"@path\":\"name\"}}}}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}";

static void t_own_row_list_refusals(ctest_t *test) {
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.nested\",\"rows\":1}", rowform_ref_deep), "one-level nested list"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.nested\",\"rows\":1}", rowform_ref_btn_in_sub), "outside the nested list"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.nested\",\"rows\":1}", rowform_ref_top_path), "relative path of a list"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.nested\",\"rows\":1}", rowform_ref_col_not_list), "relative path of a list"));
}

static void t_own_row_list_shape_and_cap_refusals(ctest_t *test) {
    static const char base[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
        "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"save\"}},"
        "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
        "\"context\":{\"rows\":{\"@path\":\"subs\"}}}}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}";
    const char *src = "\"items\":{\"read\":\"shop.nested\",\"rows\":1}";
    CHECK(test, screendoc_kit_holds(rowform_check(src, screendoc_kit_edited(base, (screendoc_kit_edit){"\"subs\"", "\"noedit\""})),
                                    "no columns marked as fields"));
    CHECK(test, screendoc_kit_holds(rowform_check(src, screendoc_kit_edited(base, (screendoc_kit_edit){"\"subs\"", "\"noid\""})),
                                    "no \"id\" column"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.nestedmany\",\"rows\":1}", base),
                                    "more than 12 field columns"));
    CHECK(test, screendoc_kit_holds(rowform_check(src, screendoc_kit_edited(base, (screendoc_kit_edit){"\"subs\"", "\"big\""})),
                                    "more than 16384 bytes"));
    CHECK_EQ_STR(test, rowform_check(src, screendoc_kit_edited(base, (screendoc_kit_edit){"\"subs\"", "\"capped\""})), "");
}

static void t_payload_sum_and_display_words_estimate(ctest_t *test) {
    static const char two_doc[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"l1\",\"l2\",\"save\"]},"
        "{\"id\":\"l1\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"n1\"}},"
        "{\"id\":\"n1\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"note\"}},"
        "{\"id\":\"l2\",\"component\":\"Column\",\"children\":{\"path\":\"/other/rows\",\"componentId\":\"n2\"}},"
        "{\"id\":\"n2\",\"component\":\"TextField\",\"label\":\"Other\",\"value\":{\"@path\":\"other_note\"}},"
        "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"t\",\"action\":{\"event\":{\"name\":\"shop.save_two\","
        "\"context\":{\"first\":{\"@path\":\"/items/rows\"},\"second\":{\"@path\":\"/other/rows\"}}}}},"
        "{\"id\":\"t\",\"component\":\"Text\",\"text\":\"Save two\"}";
    static const char two_with_form[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"l1\",\"l2\",\"tag_in\",\"save\"]},"
        "{\"id\":\"l1\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"n1\"}},"
        "{\"id\":\"n1\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"note\"}},"
        "{\"id\":\"l2\",\"component\":\"Column\",\"children\":{\"path\":\"/other/rows\",\"componentId\":\"n2\"}},"
        "{\"id\":\"n2\",\"component\":\"TextField\",\"label\":\"Other\",\"value\":{\"@path\":\"other_note\"}},"
        "{\"id\":\"tag_in\",\"component\":\"TextField\",\"label\":\"Tag\",\"value\":{\"@path\":\"/form/tag\"}},"
        "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"t\",\"action\":{\"event\":{\"name\":\"shop.save_two\","
        "\"context\":{\"first\":{\"@path\":\"/items/rows\"},\"second\":{\"@path\":\"/other/rows\"},\"tag\":{\"@path\":\"/form/tag\"}}}}},"
        "{\"id\":\"t\",\"component\":\"Text\",\"text\":\"Save two\"}";
    uint64_t shown[1] = {0x7u};
    CHECK_EQ_U64(test, screendoc_row_payload_bytes(&rowform_disp_table, shown, 1, 40), 9296u);
    CHECK_EQ_STR(test, rowform_check("\"items\":{\"read\":\"shop.big\",\"rows\":3},\"other\":{\"read\":\"shop.otherbig\",\"rows\":3}", two_doc), "");
    CHECK(test, screendoc_kit_holds(
                    rowform_check("\"items\":{\"read\":\"shop.big\",\"rows\":4},\"other\":{\"read\":\"shop.otherbig\",\"rows\":4}", two_doc),
                    "more than 16384 bytes"));
    CHECK(test, screendoc_kit_holds(
                    rowform_check("\"items\":{\"read\":\"shop.big\",\"rows\":3},\"other\":{\"read\":\"shop.otherbig\",\"rows\":3}", two_with_form),
                    "more than 16384 bytes"));
}

static const char rowform_gap_dup_in[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Row\",\"children\":[\"in1\",\"in2\"]},"
    "{\"id\":\"in1\",\"component\":\"TextField\",\"label\":\"A\",\"value\":{\"@path\":\"note\"}},"
    "{\"id\":\"in2\",\"component\":\"TextField\",\"label\":\"B\",\"value\":{\"@path\":\"note\"}}";
static const char rowform_gap_empty_sel[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"sel\"}},"
    "{\"id\":\"sel\",\"component\":\"Select\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"value\":{\"@path\":\"kind\"},\"children\":[]}";
static const char rowform_gap_data_sel[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"sel\"}},"
    "{\"id\":\"sel\",\"component\":\"Select\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"value\":{\"@path\":\"kind\"},"
    "\"children\":{\"path\":\"subs\",\"componentId\":\"opt\"}},"
    "{\"id\":\"opt\",\"component\":\"SelectOption\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"label\":\"X\",\"value\":\"cash\"}";
static const char rowform_gap_thirteen[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"in\"}},"
    "{\"id\":\"in\",\"component\":\"CheckBox\",\"label\":\"C\",\"value\":{\"@path\":\"c1\"}}";
static const char rowform_gap_big_nobtn[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"in\"}},"
    "{\"id\":\"in\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"note\"}}";
static const char rowform_gap_signin_in[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"in\"}},"
    "{\"id\":\"in\",\"component\":\"TextField\",\"label\":\"Secret\",\"value\":{\"@path\":\"secret_note\"}}";
static const char rowform_gap_signin_btn[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"btn\"}},"
    "{\"id\":\"btn\",\"component\":\"Button\",\"child\":\"t\",\"action\":{\"event\":{\"name\":\"shop.pick\","
    "\"context\":{\"item\":{\"@path\":\"signin_id\"}}}}},"
    "{\"id\":\"t\",\"component\":\"Text\",\"text\":\"Pick\"}";
static const char rowform_gap_signin_other[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"in\"}},"
    "{\"id\":\"in\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"note\"}}";

static void t_row_form_gaps_without_button_or_with_open_id(ctest_t *test) {
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.rows\",\"rows\":2}", rowform_gap_dup_in), "same column"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.rows\",\"rows\":2}", rowform_gap_empty_sel), "SelectOption"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.rows\",\"rows\":2}", rowform_gap_data_sel), "SelectOption"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.thirteen\",\"rows\":2}", rowform_gap_thirteen), "more than 12 field columns"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.big\",\"rows\":7}", rowform_gap_big_nobtn), "more than 16384 bytes"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.signin\",\"rows\":2}", rowform_gap_signin_in), "sign-in"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.signin\",\"rows\":2}", rowform_gap_signin_btn), "sign-in"));
    CHECK(test, screendoc_kit_holds(rowform_check("\"items\":{\"read\":\"shop.signin\",\"rows\":2}", rowform_gap_signin_other), "sign-in"));
}

static const char *rowform_number_choice(const char *value) {
    static char parts[ROWFORM_CHOICE_BYTES];
    (void)snprintf(parts, sizeof parts,
                   "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
                   "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"sel\"}},"
                   "{\"id\":\"sel\",\"component\":\"Select\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"value\":{\"@path\":\"count\"},"
                   "\"children\":[\"opt\"]},"
                   "{\"id\":\"opt\",\"component\":\"SelectOption\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
                   "\"label\":\"X\",\"value\":\"%s\"}",
                   value);
    return rowform_check("\"items\":{\"read\":\"shop.rows\",\"rows\":2}", parts);
}

static void t_a_number_may_be_picked_from_digits(ctest_t *test) {
    const char *said = rowform_number_choice("20");
    CHECK(test, !screendoc_kit_holds(said, "SelectOption") && !screendoc_kit_holds(said, "does not match the kind"));
    CHECK(test, screendoc_kit_holds(rowform_number_choice("none"), "digits for a number"));
    CHECK(test, screendoc_kit_holds(rowform_number_choice("-1"), "digits for a number"));
    CHECK(test, screendoc_kit_holds(rowform_number_choice(""), "SelectOption"));
    CHECK(test, screendoc_kit_holds(rowform_number_choice("1234567890"), "digits for a number"));
}

CTEST_SUITE("screendoc_rowform",
            {"all_four_row_inputs_and_list_button_pass", t_all_four_row_inputs_and_list_button_pass},
            {"row_input_refusals", t_row_input_refusals},
            {"nested_input_and_missing_id_are_refused", t_nested_input_and_missing_id_are_refused},
            {"list_button_refusals", t_list_button_refusals},
            {"payload_limit_and_list_rules_sound", t_payload_limit_and_list_rules_sound},
            {"own_row_list_button_and_nested_input_pass", t_own_row_list_button_and_nested_input_pass},
            {"own_row_list_refusals", t_own_row_list_refusals},
            {"own_row_list_shape_and_cap_refusals", t_own_row_list_shape_and_cap_refusals},
            {"payload_sum_and_display_words_estimate", t_payload_sum_and_display_words_estimate},
            {"row_form_gaps_without_button_or_with_open_id", t_row_form_gaps_without_button_or_with_open_id},
            {"a_number_may_be_picked_from_digits", t_a_number_may_be_picked_from_digits})
