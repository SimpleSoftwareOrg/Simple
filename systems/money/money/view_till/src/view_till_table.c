#include <stdint.h>

#include "systems/money/money/view_till/src/view_till_part.h"

static const rows_field view_till_columns[] = {
    {.name = "id", .shape = VIEW_TILL_SHAPE_ROOT, .key = VIEW_TILL_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_PAY, .label = "Day",
     .fact = "The date of the day"},
    {.name = "day", .shape = VIEW_TILL_SHAPE_ROOT, .key = VIEW_TILL_KEY_DAY,
     .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Day",
     .fact = "The day without an event"},
    {.name = "state", .shape = VIEW_TILL_SHAPE_ROOT, .key = VIEW_TILL_KEY_STATE,
     .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "State",
     .states = "open till",
     .fact = "Whether the day is still open or already marked only the till"},
    {.name = "income_cents", .shape = VIEW_TILL_SHAPE_ROOT, .key = VIEW_TILL_KEY_INCOME,
     .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Income",
     .fact = "What came in on this day, VAT included; left out if too large"},
    {.name = "receipts", .shape = VIEW_TILL_SHAPE_ROOT, .key = VIEW_TILL_KEY_RECEIPTS,
     .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Receipts",
     .fact = "How many receipts the till took on this day"},
    {.name = "voided", .shape = VIEW_TILL_SHAPE_ROOT, .key = VIEW_TILL_KEY_VOIDED,
     .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Voided",
     .fact = "Voided receipts of this day when not zero"},
    {.name = "to_night", .shape = VIEW_TILL_SHAPE_ROOT, .key = VIEW_TILL_KEY_TO_NIGHT,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Open",
     .thing = "night",
     .fact = "The page of that night"},
};

const rows_table view_till_sheet_table = {
    .columns = view_till_columns,
    .lists = NULL,
    .shape = VIEW_TILL_SHAPE_ROOT,
    .column_count = sizeof view_till_columns / sizeof view_till_columns[0],
    .list_count = 0,
};
