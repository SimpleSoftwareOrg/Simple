#include "apps/club/face/looks.h"
#include "systems/money/bank/view_card/view_card_sheet.h"
#include "systems/money/money/view_costs/view_costs_sheet.h"
#include "systems/money/money/view_gaps/view_gaps_sheet.h"
#include "systems/money/money/view_money/view_money_night_sheet.h"
#include "systems/money/money/view_month/view_month_sheet.h"
#include "systems/money/money/view_table/view_table_sheet.h"
#include "systems/money/money/view_till/view_till_sheet.h"
#include "systems/trade/mix/mix_attend/mix_attend_sheets.h"
#include "systems/trade/mix/mix_views/mix_views_sheets.h"

static const face_argument money_night_arguments[] = {{.name = "night", .kind = FACE_ARGUMENT_NIGHT, .required = true}};

const face_look club_look_money_night = {
    .read = "money.night",
    .thing = &view_money_sheet_night_table,
    .arguments = money_night_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_money_night_bar = {
    .read = "money.night_bar",
    .thing = &mix_views_bar_table,
    .arguments = money_night_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_money_night_door = {
    .read = "money.night_door",
    .thing = &mix_attend_door_table,
    .arguments = money_night_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_money_night_costs = {
    .read = "money.night_costs",
    .thing = &view_costs_sheet_night_table,
    .arguments = money_night_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_money_night_tips = {
    .read = "money.night_tips",
    .thing = &view_money_sheet_tips_table,
    .arguments = money_night_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

static const face_argument money_month_arguments[] = {
    {.name = "month", .kind = FACE_ARGUMENT_MONTH, .required = true},
    {.name = "card", .least = VIEW_MONTH_CARD_COSTS, .most = VIEW_MONTH_CARD_NIGHTS, .kind = FACE_ARGUMENT_NUMBER},
};

const face_look club_look_money_month = {
    .read = "money.month",
    .thing = &view_month_sheet_table,
    .arguments = money_month_arguments,
    .argument_count = 2,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

static const face_argument money_month_gaps_arguments[] = {
    {.name = "month", .kind = FACE_ARGUMENT_MONTH, .required = true},
    {.name = "part", .least = VIEW_GAPS_PART_QUESTIONS, .most = VIEW_GAPS_PART_SUM, .kind = FACE_ARGUMENT_NUMBER, .required = true},
};

const face_look club_look_money_month_gaps = {
    .read = "money.month_gaps",
    .thing = &view_gaps_sheet_table,
    .arguments = money_month_gaps_arguments,
    .argument_count = 2,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

static const face_argument money_month_till_arguments[] = {
    {.name = "month", .kind = FACE_ARGUMENT_MONTH, .required = true},
    {.name = "part", .least = VIEW_TILL_PART_OPEN, .most = VIEW_TILL_PART_ALL, .kind = FACE_ARGUMENT_NUMBER, .required = true},
};

const face_look club_look_money_month_till = {
    .read = "money.month_till",
    .thing = &view_till_sheet_table,
    .arguments = money_month_till_arguments,
    .argument_count = 2,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

static const face_argument money_month_table_arguments[] = {
    {.name = "month", .kind = FACE_ARGUMENT_MONTH, .required = true},
};

const face_look club_look_money_month_table = {
    .read = "money.month_table",
    .thing = &view_table_nights_table,
    .arguments = money_month_table_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_money_month_table_head = {
    .read = "money.month_table_head",
    .thing = &view_table_head_table,
    .arguments = money_month_table_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_money_month_table_bills = {
    .read = "money.month_table_bills",
    .thing = &view_table_bills_table,
    .arguments = money_month_table_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_money_month_table_sugs = {
    .read = "money.month_table_sugs",
    .thing = &view_table_sugs_table,
    .arguments = money_month_table_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_bank_card_check = {
    .read = "bank.card_check",
    .thing = &view_card_check_table,
    .arguments = money_night_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};
