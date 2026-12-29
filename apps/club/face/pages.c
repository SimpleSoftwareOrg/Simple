#include "apps/club/face/pages.h"

#include "apps/club/face/keycard/keycard.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/approval/approval.h"
#include "apps/club/face/mine/mine.h"
#include "apps/club/face/month/month.h"
#include "apps/club/face/night/night.h"
#include "apps/club/face/reading/reading.h"
#include "apps/club/face/waits/waits.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/money/money/view_costs/view_costs_sheet.h"
#include "systems/money/money/view_money/view_money_night_sheet.h"
#include "systems/money/money/view_month/view_month_sheet.h"
#include "systems/trade/mix/mix_attend/mix_attend_sheets.h"
#include "systems/trade/mix/mix_views/mix_views_sheets.h"
#include "systems/money/pos/view_categories/view_categories.h"
#include "systems/money/pos/view_products/view_products.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/yes_sheet/yes_sheet.h"
#include "systems/trade/recipes/recipes_ask/recipes_ask.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { PAGES_READS = 32, PAGES_PARAMETERS = 6, PAGES_LINKS = 8, PAGES_THING_BYTES = 24, PAGES_LONG_THING_BYTES = 32 };

const club_area club_areas[CLUB_AREAS] = {
    {.page = "tonight", .icon = "home"},
    {.page = "nights", .icon = "calendarToday"},
    {.page = "shifts", .icon = "person"},
    {.page = "money", .icon = "payment"},
    {.page = "bar", .icon = "localBar"},
    {.page = "knowhow", .icon = "help"},
    {.page = "posts", .icon = "send"},
};

static const screendoc_argument pages_upcoming_asks[] = {
    {.name = "limit", .least = 1, .most = CALENDAR_VIEW_LIMIT_MAX, .kind = SCREENDOC_ARGUMENT_NUMBER},
    {.name = "later", .least = 0, .most = 1, .kind = SCREENDOC_ARGUMENT_NUMBER},
    {.name = "past", .least = 1, .most = 1, .kind = SCREENDOC_ARGUMENT_NUMBER},
};
static const screendoc_argument pages_night_asks[] = {{.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT}};
static const screendoc_argument pages_month_asks[] = {
    {.name = "month", .kind = SCREENDOC_ARGUMENT_MONTH},
    {.name = "card", .least = VIEW_MONTH_CARD_COSTS, .most = VIEW_MONTH_CARD_NIGHTS, .kind = SCREENDOC_ARGUMENT_NUMBER}};
static const screendoc_argument pages_mine_asks[] = {
    {.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT},
    {.name = "days", .least = 1, .most = VIEW_SHIFTS_MINE_NIGHTS, .kind = SCREENDOC_ARGUMENT_NUMBER},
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
    {.name = "calendar.night", .table = &calendar_view_night_table, .says = "day_words", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "shifts.mine", .table = &view_shifts_mine_table, .says = "title", .arguments = pages_mine_asks, .argument_count = 2},
    {.name = "pos.list_categories", .table = &view_categories_page_table, .says = "name", .arguments = pages_group_asks, .argument_count = 1},
    {.name = "pos.list_products", .table = &view_products_page_table, .says = "name", .arguments = pages_category_asks, .argument_count = 1},
    {.name = "pos.product", .table = &view_products_page_table, .says = "name", .arguments = pages_product_asks, .argument_count = 1},
    {.name = "pos.check_changes", .table = &view_products_waiting_table, .says = "name"},
    {.name = "pos.waiting_groups", .table = &view_categories_waiting_table, .says = "name"},
    {.name = "recipes.get", .table = &recipes_ask_page_table, .says = "name", .arguments = pages_product_asks, .argument_count = 1},
    {.name = "knowhow.list", .table = &knowhow_keep_page_table, .says = "title", .arguments = pages_knowhow_asks, .argument_count = 1},
    {.name = "knowhow.get", .table = &knowhow_keep_page_table, .says = "title", .arguments = pages_article_asks, .argument_count = 1},
    {.name = "posting.not_sent_posts", .table = &posting_sheets_not_sent_table, .says = "title", .arguments = pages_posts_asks, .argument_count = 1},
    {.name = "posting.waiting_posts", .table = &posting_sheets_waiting_table, .says = "title", .arguments = pages_posts_asks, .argument_count = 1},
    {.name = "posting.waiting_count", .table = &posting_waiting_count_table, .says = "text"},
    {.name = "posting.key_store", .table = &keycard_table, .says = "title", .arguments = pages_keys_asks, .argument_count = 1},
    {.name = "posting.planned_posts", .table = &posting_sheets_planned_table, .says = "title", .arguments = pages_posts_asks, .argument_count = 1},
    {.name = "posting.one_post", .table = &posting_sheets_post_table, .says = "title", .arguments = pages_post_asks, .argument_count = 1},
    {.name = "posting.one_yes", .table = &yes_sheet_table, .says = "yes_words", .arguments = pages_post_asks, .argument_count = 1},
    {.name = "money.night", .table = &view_money_sheet_night_table, .says = "day_words", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "money.night_bar", .table = &mix_views_bar_table, .says = "day_words", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "money.night_door", .table = &mix_attend_door_table, .says = "day_words", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "money.night_costs", .table = &view_costs_sheet_night_table, .says = "day_words", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "money.night_tips", .table = &view_money_sheet_tips_table, .says = "day_words", .arguments = pages_night_asks, .argument_count = 1},
    {.name = "money.month", .table = &view_month_sheet_table, .says = "month_words", .arguments = pages_month_asks, .argument_count = 2},
    {.name = "club.night", .table = &night_table, .says = "day_words"},
    {.name = "club.night_plan", .table = &night_plan_table, .says = "day_words"},
    {.name = "club.shifts", .table = &mine_table, .says = "position"},
    {.name = "club.next_shift", .table = &mine_next_table, .says = "position"},
    {.name = "club.month", .table = &month_table, .says = "headline"},
    {.name = "club.reading", .table = &reading_table, .says = "headline"},
    {.name = "club.waits", .table = &waits_table, .says = "title"},
    {.name = "club.approval", .table = &face_approval_table, .says = "yes_words"},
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

const screendoc_rules club_documents = {.reads = pages_reads, .parameters = pages_parameters, .links = pages_links, .read_count = PAGES_READS,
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
