#include "lib/view/screendoc/tests/screendoc_compute_kit.h"

#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { SHAPE_BILL = 1, SHAPE_LINE = 2 };

static const rows_field compute_columns[] = {
    {.name = "title", .shape = SHAPE_BILL, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "guest_count", .shape = SHAPE_BILL, .key = 2, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 1, .label = "guests",
     .fact = "how many came in"},
    {.name = "till_cents", .shape = SHAPE_BILL, .key = 3, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "till",
     .fact = "money in the till"},
    {.name = "door_cents", .shape = SHAPE_BILL, .key = 4, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "door",
     .fact = "money at the door"},
    {.name = "night_day", .shape = SHAPE_BILL, .key = 5, .kind = ROWS_COLUMN_DAY, .rank = 1, .class = 1, .label = "day", .fact = "the day it began"},
    {.name = "opens_at", .shape = SHAPE_BILL, .key = 6, .kind = ROWS_COLUMN_MOMENT, .rank = 1, .class = 1, .label = "opens", .fact = "when it opens"},
    {.name = "ends_clock", .shape = SHAPE_BILL, .key = 7, .kind = ROWS_COLUMN_CLOCK, .rank = 1, .class = 1, .label = "ends", .fact = "when it ends"},
    {.name = "state", .shape = SHAPE_BILL, .key = 8, .kind = ROWS_COLUMN_STATE, .rank = 1, .class = 1, .label = "state",
     .fact = "how far it is", .states = "open paid"},
    {.name = "late", .shape = SHAPE_BILL, .key = 9, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 1, .label = "late", .fact = "it is late"},
    {.name = "to", .shape = SHAPE_BILL, .key = 10, .kind = ROWS_COLUMN_LINK, .rank = 1, .class = 1, .label = "Open"},
    {.name = "old_words", .shape = SHAPE_BILL, .key = 11, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "till"},
    {.name = "name", .shape = SHAPE_LINE, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "cents", .shape = SHAPE_LINE, .key = 2, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "amount",
     .fact = "the amount of the line"},
    {.name = "state", .shape = SHAPE_LINE, .key = 3, .kind = ROWS_COLUMN_STATE, .rank = 1, .class = 1, .label = "state",
     .fact = "the state of the line", .states = "open paid"},
    {.name = "known", .shape = SHAPE_LINE, .key = 4, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 1, .label = "known",
     .fact = "the amount is known"},
};
static const rows_list compute_lists[] = {{.name = "lines", .shape = SHAPE_LINE, .parent = SHAPE_BILL}};
static const rows_table compute_table = {
    .columns = compute_columns, .lists = compute_lists, .shape = SHAPE_BILL, .column_count = 15, .list_count = 1};
static const screendoc_read compute_reads[] = {{.name = "shop.bill", .table = &compute_table, .says = "title"}};
static const screendoc_rules compute_rules = {.reads = compute_reads, .read_count = 1, .moves = true};

const char *screendoc_kit_compute_part(const char *setting, const char *given, const char *rest) {
    const char *head = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/bill/rows\",\"componentId\":\"one\"}},"
                                            "{\"id\":\"one\",\"component\":",
                                            setting, given);
    const char *parts = screendoc_kit_joined(head, rest, "}");
    return screendoc_kit_judged(&compute_rules, screendoc_kit_small("\"bill\":{\"read\":\"shop.bill\"}", parts), "today");
}

const char *screendoc_kit_compute_text(const char *given) {
    return screendoc_kit_compute_part("\"Text\",\"juiVerbatim\":true,\"text\":", given, "");
}

const char *screendoc_kit_compute_inline(const char *given) {
    return screendoc_kit_compute_text(screendoc_kit_joined("{\"@call\":\"formatString\",\"args\":{\"value\":\"", given, "\"}}"));
}
