#include "ctest/ctest.h"
#include "lib/view/rows/guide/rows_guide.h"

enum { GUIDE_BYTES = 1024, GUIDE_FEW_BYTES = 40, SHAPE_BILL = 1, SHAPE_LINE = 2, SHAPE_NOTE = 3, SHAPE_REMARK = 4 };

static const rows_field guide_columns[] = {
    {.name = "title", .shape = SHAPE_BILL, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "till_cents", .shape = SHAPE_BILL, .key = 2, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "Till",
     .fact = "money in the till, VAT included"},
    {.name = "till", .shape = SHAPE_BILL, .key = 3, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "Till"},
    {.name = "state", .shape = SHAPE_LINE, .key = 1, .kind = ROWS_COLUMN_STATE, .rank = 1, .class = 1, .label = "State",
     .fact = "how far it is", .states = "open paid"},
    {.name = "cents", .shape = SHAPE_LINE, .key = 2, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "Line",
     .fact = "the amount of the line", .with = "state till_cents"},
    {.name = "text", .shape = SHAPE_NOTE, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = SHAPE_REMARK, .key = 1, .kind = ROWS_COLUMN_WORDS},
};
static const rows_list guide_lists[] = {
    {.name = "lines", .shape = SHAPE_LINE, .parent = SHAPE_BILL},
    {.name = "notes", .shape = SHAPE_NOTE, .parent = SHAPE_LINE},
    {.name = "remarks", .shape = SHAPE_REMARK, .parent = SHAPE_BILL},
};
static const rows_table guide_table = {.columns = guide_columns, .lists = guide_lists, .shape = SHAPE_BILL, .column_count = 7, .list_count = 3};

static void t_a_read_is_a_tree_of_lists_and_facts(ctest_t *test) {
    static char bytes[GUIDE_BYTES];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, bytes, sizeof bytes) && rows_guide(&guide_table, &out));
    CHECK_EQ_STR(test, core_buf_cstr(&out),
                 "rows, a list. Each row:\n"
                 "  title (words)\n"
                 "  till_cents (money in cents): money in the till, VAT included\n"
                 "  till (finished words): Till\n"
                 "  lines, a list. Each row:\n"
                 "    state (state, one of open, paid): how far it is\n"
                 "    cents (money in cents): the amount of the line. Only together with state and till_cents.\n"
                 "    notes, a list. Each row:\n"
                 "      text (words)\n"
                 "  remarks, a list. Each row:\n"
                 "    text (words)\n");
}

static void t_a_full_place_and_a_broken_table_are_told(ctest_t *test) {
    char bytes[GUIDE_FEW_BYTES];
    core_buf_t out;
    rows_table broken = guide_table;
    broken.columns = NULL;
    CHECK(test, core_buf_init(&out, bytes, sizeof bytes) && !rows_guide(&guide_table, &out));
    CHECK(test, core_buf_init(&out, bytes, sizeof bytes) && !rows_guide(&broken, &out));
}

static void t_an_editable_field_is_marked_in_the_guide(ctest_t *test) {
    static const rows_field fields[] = {
        {.name = "note", .shape = SHAPE_BILL, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1,
         .field = ROWS_FIELD_WORDS, .field_bytes = 20, .label = "Note"},
    };
    const rows_table table = {.columns = fields, .shape = SHAPE_BILL, .column_count = 1};
    static char bytes[GUIDE_BYTES];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, bytes, sizeof bytes) && rows_guide(&table, &out));
    CHECK_EQ_STR(test, core_buf_cstr(&out), "rows, a list. Each row:\n  note (words, field): Note\n");
}

CTEST_SUITE("rows_guide", {"a_read_is_a_tree_of_lists_and_facts", t_a_read_is_a_tree_of_lists_and_facts},
            {"a_full_place_and_a_broken_table_are_told", t_a_full_place_and_a_broken_table_are_told},
            {"an_editable_field_is_marked_in_the_guide", t_an_editable_field_is_marked_in_the_guide})
