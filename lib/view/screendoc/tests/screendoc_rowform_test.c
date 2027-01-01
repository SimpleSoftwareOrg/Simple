#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { ROWFORM_COLS = 9, ROWFORM_BIG_COLS = 14, ROWFORM_FIELDS_MAX = 32, ROWFORM_LAST = 31, ROWFORM_BYTES = 16384 };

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
    {.name = "c9", .shape = 1, .key = 10, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c10", .shape = 1, .key = 11, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c11", .shape = 1, .key = 12, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c12", .shape = 1, .key = 13, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .field = ROWS_FIELD_YES, .label = "C"},
    {.name = "c13", .shape = 1, .key = 14, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .field = ROWS_FIELD_YES, .label = "C"},
};
static const rows_table rowform_thirteen_table = {.columns = rowform_thirteen_cols, .shape = 1, .column_count = ROWFORM_BIG_COLS};

static const screendoc_read rowform_reads[] = {
    {.name = "shop.rows", .table = &rowform_table, .says = "name"},
    {.name = "shop.noid", .table = &rowform_no_id_table, .says = "note"},
    {.name = "shop.noedit", .table = &rowform_no_edit_table, .says = "name"},
    {.name = "shop.big", .table = &rowform_big_words_table, .says = "note"},
    {.name = "shop.thirteen", .table = &rowform_thirteen_table, .says = "c1"},
};
static const char *const rowform_takes[] = {"rows", "tag"};
static const screendoc_press rowform_presses[] = {
    {.name = "shop.save_rows", .takes = rowform_takes, .word = "Save rows", .take_count = 1, .may_count = 1, .lists = 1, .fields = true},
};
static const screendoc_rules rowform_rules = {
    .reads = rowform_reads, .presses = rowform_presses, .read_count = 5, .press_count = 1, .moves = true};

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
    CHECK_EQ_STR(test, rowform_check("\"items\":{\"read\":\"shop.big\",\"rows\":10}", big_doc), "");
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

CTEST_SUITE("screendoc_rowform",
            {"all_four_row_inputs_and_list_button_pass", t_all_four_row_inputs_and_list_button_pass},
            {"row_input_refusals", t_row_input_refusals},
            {"nested_input_and_missing_id_are_refused", t_nested_input_and_missing_id_are_refused},
            {"list_button_refusals", t_list_button_refusals},
            {"payload_limit_and_list_rules_sound", t_payload_limit_and_list_rules_sound})
