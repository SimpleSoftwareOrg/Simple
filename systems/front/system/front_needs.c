#include "systems/front/system/front_needs.h"

#include "systems/front/system/front_needs_bank.h"
#include "systems/front/system/front_needs_books.h"
#include "systems/front/system/front_needs_calendar.h"
#include "systems/front/system/front_needs_cases.h"
#include "systems/front/system/front_needs_cash.h"
#include "systems/front/system/front_needs_feedback.h"
#include "systems/front/system/front_needs_inbox.h"
#include "systems/front/system/front_needs_invoices.h"
#include "systems/front/system/front_needs_knowhow.h"
#include "systems/front/system/front_needs_labour.h"
#include "systems/front/system/front_needs_money.h"
#include "systems/front/system/front_needs_monthend.h"
#include "systems/front/system/front_needs_notifications.h"
#include "systems/front/system/front_needs_people.h"
#include "systems/front/system/front_needs_pos.h"
#include "systems/front/shared/front_posting/front_needs_posting.h"
#include "systems/front/system/front_needs_recipes.h"
#include "systems/front/system/front_needs_reservations.h"
#include "systems/front/system/front_needs_sales.h"
#include "systems/front/shared/front_screens/front_needs_screens.h"
#include "systems/front/shared/front_watch/front_needs_watch.h"
#include "systems/front/system/front_needs_shifts.h"
#include "systems/front/system/front_needs_supply.h"
#include "systems/front/system/front_needs_sync.h"
#include "systems/venue/people/catalog/people_areas.h"

enum { FRONT_NEED_FAMILIES = 24, FRONT_NEED_ARGUMENTS = 42, FRONT_NEED_VIEWER = 17 };

static const may_need *const front_need_parts[FRONT_NEED_FAMILIES] = {
    front_needs_calendar,
    front_needs_people,
    front_needs_sync,
    front_needs_feedback,
    front_needs_money,
    front_needs_pos,
    front_needs_reservations,
    front_needs_shifts,
    front_needs_cash,
    front_needs_notifications,
    front_needs_bank,
    front_needs_invoices,
    front_needs_books,
    front_needs_monthend,
    front_needs_labour,
    front_needs_sales,
    front_needs_knowhow,
    front_needs_recipes,
    front_needs_supply,
    front_needs_cases,
    front_needs_posting,
    front_needs_inbox,
    front_needs_screens,
    front_needs_watch,
};

static const size_t front_need_counts[FRONT_NEED_FAMILIES] = {
    sizeof front_needs_calendar / sizeof front_needs_calendar[0],
    sizeof front_needs_people / sizeof front_needs_people[0],
    sizeof front_needs_sync / sizeof front_needs_sync[0],
    sizeof front_needs_feedback / sizeof front_needs_feedback[0],
    sizeof front_needs_money / sizeof front_needs_money[0],
    sizeof front_needs_pos / sizeof front_needs_pos[0],
    sizeof front_needs_reservations / sizeof front_needs_reservations[0],
    sizeof front_needs_shifts / sizeof front_needs_shifts[0],
    sizeof front_needs_cash / sizeof front_needs_cash[0],
    sizeof front_needs_notifications / sizeof front_needs_notifications[0],
    sizeof front_needs_bank / sizeof front_needs_bank[0],
    sizeof front_needs_invoices / sizeof front_needs_invoices[0],
    sizeof front_needs_books / sizeof front_needs_books[0],
    sizeof front_needs_monthend / sizeof front_needs_monthend[0],
    sizeof front_needs_labour / sizeof front_needs_labour[0],
    sizeof front_needs_sales / sizeof front_needs_sales[0],
    sizeof front_needs_knowhow / sizeof front_needs_knowhow[0],
    sizeof front_needs_recipes / sizeof front_needs_recipes[0],
    sizeof front_needs_supply / sizeof front_needs_supply[0],
    sizeof front_needs_cases / sizeof front_needs_cases[0],
    sizeof front_needs_posting / sizeof front_needs_posting[0],
    sizeof front_needs_inbox / sizeof front_needs_inbox[0],
    sizeof front_needs_screens / sizeof front_needs_screens[0],
    sizeof front_needs_watch / sizeof front_needs_watch[0],
};

static const front_why *const front_why_parts[FRONT_NEED_FAMILIES] = {
    front_whys_calendar,
    front_whys_people,
    front_whys_sync,
    front_whys_feedback,
    front_whys_money,
    front_whys_pos,
    front_whys_reservations,
    front_whys_shifts,
    front_whys_cash,
    front_whys_notifications,
    front_whys_bank,
    front_whys_invoices,
    front_whys_books,
    front_whys_monthend,
    front_whys_labour,
    front_whys_sales,
    front_whys_knowhow,
    front_whys_recipes,
    front_whys_supply,
    front_whys_cases,
    front_whys_posting,
    front_whys_inbox,
    front_whys_screens,
    front_whys_watch,
};

static const size_t front_why_counts[FRONT_NEED_FAMILIES] = {
    sizeof front_whys_calendar / sizeof front_whys_calendar[0],
    sizeof front_whys_people / sizeof front_whys_people[0],
    sizeof front_whys_sync / sizeof front_whys_sync[0],
    sizeof front_whys_feedback / sizeof front_whys_feedback[0],
    sizeof front_whys_money / sizeof front_whys_money[0],
    sizeof front_whys_pos / sizeof front_whys_pos[0],
    sizeof front_whys_reservations / sizeof front_whys_reservations[0],
    sizeof front_whys_shifts / sizeof front_whys_shifts[0],
    sizeof front_whys_cash / sizeof front_whys_cash[0],
    sizeof front_whys_notifications / sizeof front_whys_notifications[0],
    sizeof front_whys_bank / sizeof front_whys_bank[0],
    sizeof front_whys_invoices / sizeof front_whys_invoices[0],
    sizeof front_whys_books / sizeof front_whys_books[0],
    sizeof front_whys_monthend / sizeof front_whys_monthend[0],
    sizeof front_whys_labour / sizeof front_whys_labour[0],
    sizeof front_whys_sales / sizeof front_whys_sales[0],
    sizeof front_whys_knowhow / sizeof front_whys_knowhow[0],
    sizeof front_whys_recipes / sizeof front_whys_recipes[0],
    sizeof front_whys_supply / sizeof front_whys_supply[0],
    sizeof front_whys_cases / sizeof front_whys_cases[0],
    sizeof front_whys_posting / sizeof front_whys_posting[0],
    sizeof front_whys_inbox / sizeof front_whys_inbox[0],
    sizeof front_whys_screens / sizeof front_whys_screens[0],
    sizeof front_whys_watch / sizeof front_whys_watch[0],
};

static const may_argument_row front_need_arguments[FRONT_NEED_ARGUMENTS] = {
    {.action = "shifts.assign", .argument = "pay_cents", .term = {.area = PEOPLE_AREA_PAY, .level = MAY_CHANGE}},
    {.action = "shifts.add", .argument = "pay_cents", .term = {.area = PEOPLE_AREA_PAY, .level = MAY_CHANGE}},
    {.action = "reservations.update", .argument = "notes", .term = {.area = PEOPLE_AREA_CONTACTS, .level = MAY_CHANGE}},
    {.action = "reservations.book", .argument = "phone", .term = {.area = PEOPLE_AREA_CONTACTS, .level = MAY_CHANGE}},
    {.action = "reservations.book", .argument = "email", .term = {.area = PEOPLE_AREA_CONTACTS, .level = MAY_CHANGE}},
    {.action = "reservations.book", .argument = "notes", .term = {.area = PEOPLE_AREA_CONTACTS, .level = MAY_CHANGE}},
    {.action = "cash.add", .argument = "replaces_entry_id", .term = {.area = PEOPLE_AREA_NIGHT, .level = MAY_CHANGE}},
    {.action = "calendar.upcoming", .argument = "limit"},
    {.action = "calendar.upcoming", .argument = "later"},
    {.action = "calendar.upcoming", .argument = "past"},
    {.action = "calendar.night", .argument = "night"},
    {.action = "shifts.mine", .argument = "night"},
    {.action = "shifts.mine", .argument = "days"},
    {.action = "shifts.mine", .argument = "next"},
    {.action = "pos.list_categories", .argument = "group"},
    {.action = "pos.list_products", .argument = "category"},
    {.action = "pos.product", .argument = "product"},
    {.action = "recipes.get", .argument = "product"},
    {.action = "knowhow.list", .argument = "to_read"},
    {.action = "knowhow.get", .argument = "article"},
    {.action = "posting.one_post", .argument = "post"},
    {.action = "posting.not_sent_posts", .argument = "limit"},
    {.action = "posting.waiting_posts", .argument = "limit"},
    {.action = "posting.key_store", .argument = "show"},
    {.action = "posting.planned_posts", .argument = "limit"},
    {.action = "money.night", .argument = "night"},
    {.action = "money.night_bar", .argument = "night"},
    {.action = "money.night_door", .argument = "night"},
    {.action = "money.night_costs", .argument = "night"},
    {.action = "money.night_tips", .argument = "night"},
    {.action = "bank.card_check", .argument = "night"},
    {.action = "posting.one_yes", .argument = "post"},
    {.action = "money.month", .argument = "month"},
    {.action = "money.month", .argument = "card"},
    {.action = "money.month_gaps", .argument = "month"},
    {.action = "money.month_gaps", .argument = "part"},
    {.action = "money.month_till", .argument = "month"},
    {.action = "money.month_till", .argument = "part"},
    {.action = "money.month_table", .argument = "month"},
    {.action = "money.month_table_head", .argument = "month"},
    {.action = "money.month_table_bills", .argument = "month"},
    {.action = "money.month_table_sugs", .argument = "month"},
};

const char *const front_page_reads[FRONT_PAGE_READS] = {
    "calendar.night",        "calendar.line_up_due",  "pos.product",           "pos.waiting_groups",
    "posting.not_sent_posts", "posting.waiting_posts", "posting.waiting_count", "posting.key_store",
    "posting.planned_posts", "posting.one_post", "posting.one_yes",
    "money.night",           "money.night_bar",       "money.night_door",
    "money.night_costs",     "money.night_tips",
    "money.month",           "money.month_gaps",      "money.month_till",      "money.month_table",     "money.month_table_head",
    "money.month_table_bills", "money.month_table_sugs", "bank.card_check",
    "system.now",            "system.requests",       "system.outside",        "system.room",           "system.slowest",
    "system.tables",
};

const front_page_argument front_page_arguments[FRONT_PAGE_ARGUMENTS] = {
    {"calendar.upcoming", "later"},     {"calendar.upcoming", "past"},     {"calendar.night", "night"},
    {"shifts.mine", "night"},           {"shifts.mine", "days"},           {"shifts.mine", "next"},
    {"pos.list_categories", "group"},   {"pos.product", "product"},        {"posting.one_post", "post"},
    {"posting.one_yes", "post"},        {"posting.not_sent_posts", "limit"}, {"posting.waiting_posts", "limit"},
    {"posting.key_store", "show"},      {"posting.planned_posts", "limit"}, {"money.night", "night"},
    {"money.night_bar", "night"},       {"money.night_door", "night"},     {"money.night_costs", "night"},
    {"money.night_tips", "night"},      {"money.month", "month"},          {"money.month", "card"},
    {"money.month_gaps", "month"},      {"money.month_gaps", "part"},      {"money.month_till", "month"},
    {"money.month_till", "part"},       {"money.month_table", "month"},
    {"money.month_table_head", "month"}, {"money.month_table_bills", "month"}, {"money.month_table_sugs", "month"}, {"bank.card_check", "night"},
};

static const char *const front_need_viewer[FRONT_NEED_VIEWER] = {
    "calendar.upcoming",  "calendar.night",        "shifts.mine",           "pos.list_categories", "pos.list_products",
    "pos.product",        "pos.check_changes",     "pos.waiting_groups",    "recipes.get",         "knowhow.list",
    "knowhow.get",        "posting.not_sent_posts", "posting.waiting_posts", "posting.planned_posts", "posting.one_post",
    "posting.one_yes",    "money.night",
};

const may_needs front_needs = {.parts = front_need_parts,
                               .part_counts = front_need_counts,
                               .part_count = FRONT_NEED_FAMILIES,
                               .areas = &people_areas,
                               .arguments = front_need_arguments,
                               .argument_count = FRONT_NEED_ARGUMENTS,
                               .viewer = front_need_viewer,
                               .viewer_count = FRONT_NEED_VIEWER};

const front_whys front_need_whys = {.parts = front_why_parts, .part_counts = front_why_counts, .part_count = FRONT_NEED_FAMILIES};
