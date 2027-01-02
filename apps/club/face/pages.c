#include "apps/club/face/pages.h"

#include "apps/club/face/keycard/keycard.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/month/month.h"
#include "apps/club/face/presses/club_presses.h"
#include "apps/club/face/night/night.h"
#include "apps/club/face/system/system_card.h"
#include "apps/club/face/waits/waits.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/money/bank/view_card/view_card_sheet.h"
#include "systems/money/money/view_costs/view_costs_sheet.h"
#include "systems/money/money/view_gaps/view_gaps_sheet.h"
#include "systems/money/money/view_money/view_money_night_sheet.h"
#include "systems/money/money/view_month/view_month_sheet.h"
#include "systems/money/money/view_table/view_table_sheet.h"
#include "systems/money/money/view_till/view_till_sheet.h"
#include "systems/trade/mix/mix_attend/mix_attend_sheets.h"
#include "systems/trade/mix/mix_views/mix_views_sheets.h"
#include "systems/money/pos/view_categories/view_categories.h"
#include "systems/money/pos/view_products/view_products.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/trade/recipes/recipes_ask/recipes_ask.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { PAGES_READS = 41, PAGES_PARAMETERS = 6, PAGES_LINKS = 8, PAGES_THING_BYTES = 24, PAGES_LONG_THING_BYTES = 32 };

static const screendoc_argument pages_upcoming_asks[] = {
    {.name = "limit", .least = 1, .most = CALENDAR_VIEW_LIMIT_MAX, .kind = SCREENDOC_ARGUMENT_NUMBER},
    {.name = "later", .least = 0, .most = 1, .kind = SCREENDOC_ARGUMENT_NUMBER},
    {.name = "past", .least = 1, .most = 1, .kind = SCREENDOC_ARGUMENT_NUMBER},
};
static const screendoc_argument pages_night_asks[] = {{.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT}};
static const screendoc_argument pages_month_asks[] = {
    {.name = "month", .kind = SCREENDOC_ARGUMENT_MONTH},
    {.name = "card", .least = VIEW_MONTH_CARD_COSTS, .most = VIEW_MONTH_CARD_NIGHTS, .kind = SCREENDOC_ARGUMENT_NUMBER}};
static const screendoc_argument pages_month_gaps_asks[] = {
    {.name = "month", .kind = SCREENDOC_ARGUMENT_MONTH},
    {.name = "part", .least = VIEW_GAPS_PART_QUESTIONS, .most = VIEW_GAPS_PART_SUM, .kind = SCREENDOC_ARGUMENT_NUMBER}};
static const screendoc_argument pages_month_till_asks[] = {
    {.name = "month", .kind = SCREENDOC_ARGUMENT_MONTH},
    {.name = "part", .least = VIEW_TILL_PART_OPEN, .most = VIEW_TILL_PART_ALL, .kind = SCREENDOC_ARGUMENT_NUMBER}};
static const screendoc_argument pages_month_table_asks[] = {
    {.name = "month", .kind = SCREENDOC_ARGUMENT_MONTH}};
static const screendoc_argument pages_mine_asks[] = {
    {.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT},
    {.name = "days", .least = 1, .most = VIEW_SHIFTS_MINE_NIGHTS, .kind = SCREENDOC_ARGUMENT_NUMBER},
    {.name = "next", .least = 1, .most = 1, .kind = SCREENDOC_ARGUMENT_NUMBER},
};

static const screendoc_argument pages_group_asks[] = {{.name = "group", .least = 1, .most = PAGES_THING_BYTES, .kind = SCREENDOC_ARGUMENT_PICK}};
static const screendoc_argument pages_category_asks[] = {{.name = "category", .least = 1, .most = PAGES_THING_BYTES, .kind = SCREENDOC_ARGUMENT_PICK}};
static const screendoc_argument pages_product_asks[] = {{.name = "product", .least = 1, .most = PAGES_THING_BYTES, .kind = SCREENDOC_ARGUMENT_PICK}};

static const screendoc_argument pages_knowhow_asks[] = {{.name = "to_read", .least = 0, .most = 2, .kind = SCREENDOC_ARGUMENT_NUMBER}};
static const screendoc_argument pages_article_asks[] = {{.name = "article", .least = 1, .most = PAGES_LONG_THING_BYTES, .kind = SCREENDOC_ARGUMENT_PICK}};
static const screendoc_argument pages_posts_asks[] = {{.name = "limit", .least = 1, .most = ROWS_PAGE_ROWS, .kind = SCREENDOC_ARGUMENT_NUMBER}};
static const screendoc_argument pages_keys_asks[] = {
    {.name = "show", .least = KEYCARD_SHOW_WRONG, .most = KEYCARD_SHOW_NOW, .kind = SCREENDOC_ARGUMENT_NUMBER}};
static const screendoc_argument pages_post_asks[] = {{.name = "post", .least = 1, .most = PAGES_LONG_THING_BYTES, .kind = SCREENDOC_ARGUMENT_PICK}};

static const screendoc_read pages_reads[PAGES_READS] = {
    {.name = "calendar.upcoming", .table = &calendar_view_upcoming_table, .says = "title", .arguments = pages_upcoming_asks, .argument_count = 3},
    {.name = "calendar.night", .table = &calendar_view_night_table, .says = "night_day", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "shifts.mine", .table = &view_shifts_mine_table, .says = "event_title", .arguments = pages_mine_asks, .argument_count = 3},
    {.name = "pos.list_categories", .table = &view_categories_page_table, .says = "name", .arguments = pages_group_asks, .argument_count = 1},
    {.name = "pos.list_products", .table = &view_products_page_table, .says = "name", .arguments = pages_category_asks, .argument_count = 1},
    {.name = "pos.product", .table = &view_products_page_table, .says = "name", .arguments = pages_product_asks, .argument_count = 1},
    {.name = "pos.check_changes", .table = &view_products_waiting_table, .says = "name"},
    {.name = "pos.waiting_groups", .table = &view_categories_waiting_table, .says = "name"},
    {.name = "recipes.get", .table = &recipes_ask_page_table, .says = "name", .arguments = pages_product_asks, .argument_count = 1},
    {.name = "knowhow.list", .table = &knowhow_keep_page_table, .says = "title", .arguments = pages_knowhow_asks, .argument_count = 1},
    {.name = "knowhow.get", .table = &knowhow_keep_article_table, .says = "title", .arguments = pages_article_asks, .argument_count = 1},
    {.name = "posting.not_sent_posts", .table = &posting_sheets_list_table, .says = "name", .arguments = pages_posts_asks, .argument_count = 1},
    {.name = "posting.waiting_posts", .table = &posting_sheets_list_table, .says = "name", .arguments = pages_posts_asks, .argument_count = 1},
    {.name = "posting.waiting_count", .table = &posting_waiting_count_table},
    {.name = "posting.key_store", .table = &keycard_table, .says = "id", .arguments = pages_keys_asks, .argument_count = 1},
    {.name = "posting.planned_posts", .table = &posting_sheets_list_table, .says = "name", .arguments = pages_posts_asks, .argument_count = 1},
    {.name = "posting.one_post", .table = &posting_sheets_whole_table, .says = "name", .arguments = pages_post_asks, .argument_count = 1},
    {.name = "posting.one_yes", .table = &yes_sheet_table, .says = "person", .arguments = pages_post_asks, .argument_count = 1},
    {.name = "money.night", .table = &view_money_sheet_night_table, .says = "night_day", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "money.night_bar", .table = &mix_views_bar_table, .says = "night_day", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "money.night_door", .table = &mix_attend_door_table, .says = "night_day", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "money.night_costs", .table = &view_costs_sheet_night_table, .says = "night_day", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "money.night_tips", .table = &view_money_sheet_tips_table, .says = "night_day", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "money.month", .table = &view_month_sheet_table, .says = "month_day", .arguments = pages_month_asks, .argument_count = 2},
    {.name = "money.month_gaps", .table = &view_gaps_sheet_table, .arguments = pages_month_gaps_asks, .argument_count = 2},
    {.name = "money.month_till", .table = &view_till_sheet_table, .arguments = pages_month_till_asks, .argument_count = 2},
    {.name = "money.month_table", .table = &view_table_nights_table, .arguments = pages_month_table_asks, .argument_count = 1},
    {.name = "money.month_table_head", .table = &view_table_head_table, .arguments = pages_month_table_asks, .argument_count = 1},
    {.name = "money.month_table_bills", .table = &view_table_bills_table, .arguments = pages_month_table_asks, .argument_count = 1},
    {.name = "money.month_table_sugs", .table = &view_table_sugs_table, .arguments = pages_month_table_asks, .argument_count = 1},
    {.name = "bank.card_check", .table = &view_card_check_table, .says = "night_day", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "system.now", .table = &system_card_now_table},
    {.name = "system.requests", .table = &system_card_requests_table},
    {.name = "system.outside", .table = &system_card_outside_table},
    {.name = "system.room", .table = &system_card_room_table},
    {.name = "system.slowest", .table = &system_card_slowest_table},
    {.name = "system.tables", .table = &system_card_tables_table},
    {.name = "club.night", .table = &night_table, .says = NULL},
    {.name = "club.night_plan", .table = &night_table, .says = NULL},
    {.name = "club.month", .table = &month_table, .says = NULL},
    {.name = "club.waits", .table = &waits_table},
};

static const screendoc_parameter pages_parameters[PAGES_PARAMETERS] = {
    {.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT},
    {.name = "month", .kind = SCREENDOC_ARGUMENT_MONTH},
    {.name = "days", .kind = SCREENDOC_ARGUMENT_NUMBER},
    {.name = "rows", .kind = SCREENDOC_ARGUMENT_NUMBER},
    {.name = "later", .kind = SCREENDOC_ARGUMENT_NUMBER},
    {.name = "thing", .kind = SCREENDOC_ARGUMENT_PICK},
};

static const char *const pages_links[PAGES_LINKS] = {"staff", "keys", "shift_sheet", "site", "store", "key_1", "key_2", "key_3"};

const screendoc_rules club_documents = {.reads = pages_reads, .parameters = pages_parameters, .links = pages_links, .presses = club_presses,
                                        .read_count = PAGES_READS, .press_count = CLUB_PRESSES,
                                        .parameter_count = PAGES_PARAMETERS, .link_count = PAGES_LINKS, .moves = true};

const screenblock_need club_class_needs[SCREENBLOCK_CLASSES] = {
    [ROWS_CLASS_OPEN - 1] = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_STAFF - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_PAY - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_MONEY - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_GUEST - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_CONTACT - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_SPECIAL - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_ACCOUNT - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
    [ROWS_CLASS_SIGNIN - 1] = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
};

const char *const club_class_words[SCREENBLOCK_CLASSES] = {
    "this", "the team", "pay", "the money", "guests", "contacts", "notes", "accounts", "keys",
};
