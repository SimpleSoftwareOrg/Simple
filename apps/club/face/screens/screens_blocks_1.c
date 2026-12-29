#include "apps/club/face/screens/screens_blocks.h"

#include <stddef.h>

static const char *const screens_blocks_tonight_pages[] = {"tonight"};

static const char *const screens_blocks_night_plan_pages[] = {"night"};

static const char *const screens_blocks_my_shifts_days[] = {"7", "14", "31"};
static const screenblock_setting screens_blocks_my_shifts_settings[] = {
    {.key = "days", .title = "How far ahead", .counting_word = "nights", .first = "14",
     .choices = screens_blocks_my_shifts_days, .choice_count = 3, .kind = SCREENBLOCK_CHOICE},
};
static const char *const screens_blocks_my_shifts_pages[] = {"tonight", "shifts"};

static const char *const screens_blocks_coming_later[] = {"0", "1"};
static const screenblock_setting screens_blocks_coming_settings[] = {
    {.key = "rows", .title = "How many", .counting_word = "nights", .first = "5",
     .least = 3, .most = 40, .step = 1, .kind = SCREENBLOCK_NUMBER},
    {.key = "later", .title = "Begin after", .counting_word = "nights", .first = "0",
     .choices = screens_blocks_coming_later, .choice_count = 2, .kind = SCREENBLOCK_CHOICE},
};
static const char *const screens_blocks_coming_pages[] = {"tonight", "nights"};

static const char *const screens_blocks_links_pages[] = {"menu"};

static const char *const screens_blocks_next_nights_pages[] = {"tonight"};

static const char *const screens_blocks_earlier_nights_pages[] = {"nights"};

static const char *const screens_blocks_month_pages[] = {"nights"};

static const char *const screens_blocks_next_shift_pages[] = {"tonight"};

static const char *const screens_blocks_waits_pages[] = {"tonight"};

static const char *const screens_blocks_categories_pages[] = {"bar"};

static const char *const screens_blocks_products_pages[] = {"group"};

static const char *const screens_blocks_product_pages[] = {"product"};

static const char *const screens_blocks_till_changes_pages[] = {"bar"};

static const char *const screens_blocks_articles_pages[] = {"knowhow"};

static const char *const screens_blocks_must_read_pages[] = {"knowhow"};

static const char *const screens_blocks_article_pages[] = {"article"};

static const char *const screens_blocks_night_money_pages[] = {"night", "money_night"};

static const char *const screens_blocks_night_bar_pages[] = {"money_night", "sold_night"};

static const char *const screens_blocks_night_door_pages[] = {"money_night", "sold_night"};

static const char *const screens_blocks_night_costs_pages[] = {"money_night"};

static const char *const screens_blocks_night_left_pages[] = {"money_night"};

static const char *const screens_blocks_night_tips_pages[] = {"money_night"};

static const char *const screens_blocks_month_below_pages[] = {"money_month"};

static const char *const screens_blocks_month_left_pages[] = {"money_month"};

static const char *const screens_blocks_month_lines_pages[] = {"money_month"};

static const char *const screens_blocks_month_nights_pages[] = {"money_month"};

static const screenblock_setting screens_blocks_posts_waiting_settings[] = {
    {.key = "rows", .title = "How many", .counting_word = "posts", .first = "5",
     .least = 3, .most = 10, .step = 1, .kind = SCREENBLOCK_NUMBER},
};
static const char *const screens_blocks_posts_waiting_pages[] = {"posts"};

static const screenblock_setting screens_blocks_posts_planned_settings[] = {
    {.key = "rows", .title = "How many", .counting_word = "posts", .first = "5",
     .least = 3, .most = 10, .step = 1, .kind = SCREENBLOCK_NUMBER},
};
static const char *const screens_blocks_posts_planned_pages[] = {"posts"};

static const char *const screens_blocks_post_pages[] = {"post"};

static const screenblock_setting screens_blocks_posts_not_sent_settings[] = {
    {.key = "rows", .title = "How many", .counting_word = "posts", .first = "5",
     .least = 3, .most = 10, .step = 1, .kind = SCREENBLOCK_NUMBER},
};
static const char *const screens_blocks_posts_not_sent_pages[] = {"posts"};

static const char *const screens_blocks_post_approval_pages[] = {"post"};

static const char *const screens_blocks_keys_fine_pages[] = {"posts"};

static const char *const screens_blocks_keys_now_pages[] = {"tonight"};

static const char *const screens_blocks_keys_wrong_pages[] = {"posts"};

static const screenblock_row screens_blocks_rows[] = {
    {.name = "tonight", .title = "Tonight's event",
     .says = "Tonight's event, with your shift, tickets and line-up.",
     .number = 1, .since = 1, .reads = 3, .self_titled = true, .quiet = false, .card = true,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 45, .kept = 5824, .drawn = 125}, .needs_place = "",
     .pages = screens_blocks_tonight_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "night_plan", .title = "Events",
     .says = "The events of one night, with your shift, tickets and line-up.",
     .number = 2, .since = 2, .reads = 2, .self_titled = true, .quiet = false,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 50, .kept = 6016, .drawn = 60}, .needs_place = "night",
     .pages = screens_blocks_night_plan_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "my_shifts", .title = "Your next shifts",
     .says = "When and where you work next.",
     .number = 3, .since = 3, .reads = 1, .self_titled = false, .quiet = false, .beside = true,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 45, .kept = 7104, .drawn = 100}, .needs_place = "",
     .pages = screens_blocks_my_shifts_pages, .page_count = 2, .settings = screens_blocks_my_shifts_settings, .setting_count = 1},
    {.name = "coming", .title = "Coming nights",
     .says = "The next nights with an event.",
     .number = 4, .since = 4, .reads = 1, .self_titled = false, .quiet = false, .card = true,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 20, .kept = 2752, .drawn = 70}, .needs_place = "",
     .pages = screens_blocks_coming_pages, .page_count = 2, .settings = screens_blocks_coming_settings, .setting_count = 2},
    {.name = "links", .title = "Other pages",
     .says = "Buttons to the club's other pages.",
     .number = 5, .since = 5, .reads = 0, .self_titled = false, .quiet = false, .card = true,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 15, .kept = 2176, .drawn = 15}, .needs_place = "",
     .pages = screens_blocks_links_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "next_nights", .title = "Coming nights",
     .says = "The next three nights after tonight.",
     .number = 6, .since = 18, .reads = 1, .self_titled = false, .quiet = false, .card = true,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 15, .kept = 1856, .drawn = 30}, .needs_place = "",
     .pages = screens_blocks_next_nights_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "earlier_nights", .title = "Earlier nights",
     .says = "The last nights that are over.",
     .number = 7, .since = 19, .reads = 1, .self_titled = false, .quiet = false, .card = true,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 15, .kept = 1792, .drawn = 30}, .needs_place = "",
     .pages = screens_blocks_earlier_nights_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "month", .title = "The month",
     .says = "The nights of the month, and what is on from the chosen day.",
     .number = 8, .since = 25, .reads = 3, .self_titled = true, .quiet = false, .broad = true,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 30, .kept = 4096, .drawn = 55}, .needs_place = "",
     .pages = screens_blocks_month_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "next_shift", .title = "Your next shift",
     .says = "Your next shift after tonight.",
     .number = 9, .since = 26, .reads = 1, .self_titled = false, .quiet = true, .card = true, .aside = true,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 25, .kept = 3392, .drawn = 25}, .needs_place = "",
     .pages = screens_blocks_next_shift_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "waits", .title = "Waits for you",
     .says = "Posts and articles waiting for you.",
     .number = 10, .since = 27, .reads = 2, .self_titled = true, .quiet = true,
     .need = {.kind = SCREENBLOCK_OWN, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 15, .kept = 2112, .drawn = 15}, .needs_place = "",
     .pages = screens_blocks_waits_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "categories", .title = "The menu",
     .says = "The groups of the menu, and how much of each is on sale.",
     .number = 21, .since = 6, .reads = 1, .self_titled = false, .quiet = false, .card = true, .aside = true,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 10, .kept = 1408, .drawn = 20}, .needs_place = "",
     .pages = screens_blocks_categories_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "products", .title = "One group of the menu",
     .says = "What is on sale in one group, with the prices of the till.",
     .number = 22, .since = 7, .reads = 2, .self_titled = true, .quiet = false, .card = true,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 15, .kept = 2176, .drawn = 25}, .needs_place = "group",
     .pages = screens_blocks_products_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "product", .title = "One drink",
     .says = "Its price in the till, and what goes into it.",
     .number = 23, .since = 8, .reads = 2, .self_titled = true, .quiet = false,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 30, .kept = 3968, .drawn = 40}, .needs_place = "product",
     .pages = screens_blocks_product_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "till_changes", .title = "Waiting for the till",
     .says = "Changes of the menu the till does not have yet, or refused.",
     .number = 24, .since = 9, .reads = 2, .self_titled = false, .quiet = true, .card = true,
     .leads = {"change not in the till yet", "changes not in the till yet"},
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 15, .kept = 1984, .drawn = 20}, .needs_place = "",
     .pages = screens_blocks_till_changes_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "articles", .title = "Articles",
     .says = "Every article of the know-how that is for you.",
     .number = 25, .since = 10, .reads = 1, .self_titled = false, .quiet = false, .card = true,
     .need = {.kind = SCREENBLOCK_OWN, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 10, .kept = 1472, .drawn = 25}, .needs_place = "",
     .pages = screens_blocks_articles_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "must_read", .title = "Please read",
     .says = "What you must read and have not confirmed yet.",
     .number = 26, .since = 11, .reads = 1, .self_titled = true, .quiet = true,
     .need = {.kind = SCREENBLOCK_OWN, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 15, .kept = 1920, .drawn = 30}, .needs_place = "",
     .pages = screens_blocks_must_read_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "article", .title = "One article",
     .says = "Its text, line by line, and what to see also.",
     .number = 27, .since = 12, .reads = 1, .self_titled = true, .quiet = false,
     .need = {.kind = SCREENBLOCK_OWN, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 40, .kept = 6528, .drawn = 40}, .needs_place = "article",
     .pages = screens_blocks_article_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "night_money", .title = "Money",
     .says = "What came in on one night, how it was paid, and the tips.",
     .number = 41, .since = 17, .reads = 1, .self_titled = false, .quiet = true, .card = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 25, .kept = 3456, .drawn = 40}, .needs_place = "night",
     .pages = screens_blocks_night_money_pages, .page_count = 2, .settings = NULL, .setting_count = 0},
    {.name = "night_bar", .title = "What the bar sold",
     .says = "The groups and best sellers of one night at the bar.",
     .number = 42, .since = 20, .reads = 1, .self_titled = true, .quiet = false, .beside = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 24, .kept = 2624, .drawn = 60}, .needs_place = "night",
     .pages = screens_blocks_night_bar_pages, .page_count = 2, .settings = NULL, .setting_count = 0},
    {.name = "night_door", .title = "Tickets",
     .says = "The tickets of one night by price, and the visitors.",
     .number = 43, .since = 21, .reads = 1, .self_titled = false, .quiet = false, .card = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 24, .kept = 2624, .drawn = 60}, .needs_place = "night",
     .pages = screens_blocks_night_door_pages, .page_count = 2, .settings = NULL, .setting_count = 0},
    {.name = "night_costs", .title = "Costs of this night",
     .says = "Each cost of one night and where its figure comes from.",
     .number = 44, .since = 22, .reads = 1, .self_titled = false, .quiet = false, .card = true, .beside = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 15, .kept = 1664, .drawn = 100}, .needs_place = "night",
     .pages = screens_blocks_night_costs_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "night_left", .title = "What is left",
     .says = "What is left of one night, and which costs are missing.",
     .number = 45, .since = 23, .reads = 1, .self_titled = true, .quiet = false,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 40, .kept = 4672, .drawn = 80}, .needs_place = "night",
     .pages = screens_blocks_night_left_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "night_tips", .title = "Tips, for the staff",
     .says = "Tips of one night at the till and on the card terminal.",
     .number = 46, .since = 24, .reads = 1, .self_titled = false, .quiet = false, .card = true, .beside = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 10, .kept = 1152, .drawn = 20}, .needs_place = "night",
     .pages = screens_blocks_night_tips_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "month_below", .title = "Not in the result",
     .says = "What was paid or given and is not in the result.",
     .number = 47, .since = 32, .reads = 1, .self_titled = true, .quiet = true, .beside = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 20, .kept = 7232, .drawn = 150}, .needs_place = "",
     .pages = screens_blocks_month_below_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "month_left", .title = "What stays",
     .says = "What stays from one month, and what it is made of.",
     .number = 48, .since = 33, .reads = 1, .self_titled = true, .quiet = false,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 55, .kept = 24576, .drawn = 80}, .needs_place = "",
     .pages = screens_blocks_month_left_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "month_lines", .title = "Costs of the month",
     .says = "The costs that belong to the whole month.",
     .number = 49, .since = 34, .reads = 1, .self_titled = true, .quiet = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 25, .kept = 9536, .drawn = 200}, .needs_place = "",
     .pages = screens_blocks_month_lines_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "month_nights", .title = "The nights",
     .says = "The nights of one month, with what came in and what each cost.",
     .number = 50, .since = 35, .reads = 1, .self_titled = true, .quiet = true, .beside = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 80, .kept = 24576, .drawn = 250}, .needs_place = "",
     .pages = screens_blocks_month_nights_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "posts_waiting", .title = "Waiting",
     .says = "Posts that wait for somebody, the nearest event first.",
     .number = 81, .since = 13, .reads = 1, .self_titled = false, .quiet = false, .card = true,
     .leads = {"post waits", "posts wait"},
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 30, .kept = 3712, .drawn = 45}, .needs_place = "",
     .pages = screens_blocks_posts_waiting_pages, .page_count = 1, .settings = screens_blocks_posts_waiting_settings, .setting_count = 1},
    {.name = "posts_planned", .title = "Planned",
     .says = "Posts with a time, the next one first.",
     .number = 82, .since = 14, .reads = 1, .self_titled = false, .quiet = true, .card = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 20, .kept = 2816, .drawn = 40}, .needs_place = "",
     .pages = screens_blocks_posts_planned_pages, .page_count = 1, .settings = screens_blocks_posts_planned_settings, .setting_count = 1},
    {.name = "post", .title = "Post",
     .says = "One post as it goes out, with its text and its places.",
     .number = 83, .since = 15, .reads = 1, .self_titled = true, .quiet = false,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 50, .kept = 5952, .drawn = 65}, .needs_place = "post",
     .pages = screens_blocks_post_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "posts_not_sent", .title = "Not sent",
     .says = "Posts that were not sent although their event is still ahead.",
     .number = 84, .since = 16, .reads = 1, .self_titled = false, .quiet = true, .card = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 20, .kept = 2752, .drawn = 35}, .needs_place = "",
     .pages = screens_blocks_posts_not_sent_pages, .page_count = 1, .settings = screens_blocks_posts_not_sent_settings, .setting_count = 1},
    {.name = "post_approval", .title = "Approval",
     .says = "Who approved the text, and whether that approval still counts.",
     .number = 85, .since = 28, .reads = 1, .self_titled = true, .quiet = true, .card = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 10, .kept = 1408, .drawn = 15}, .needs_place = "post",
     .pages = screens_blocks_post_approval_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "keys_fine", .title = "Keys for posting",
     .says = "The keys for posting, when all are there.",
     .number = 86, .since = 29, .reads = 1, .self_titled = true, .quiet = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 10, .kept = 2112, .drawn = 10}, .needs_place = "",
     .pages = screens_blocks_keys_fine_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "keys_now", .title = "Keys for posting",
     .says = "What is wrong with the keys and stops posts now.",
     .number = 87, .since = 30, .reads = 1, .self_titled = true, .quiet = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 10, .kept = 21312, .drawn = 10}, .needs_place = "",
     .pages = screens_blocks_keys_now_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
    {.name = "keys_wrong", .title = "Keys for posting",
     .says = "What is wrong with the keys for posting.",
     .number = 88, .since = 31, .reads = 1, .self_titled = true, .quiet = true,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .weight = {.parts = 15, .kept = 24576, .drawn = 15}, .needs_place = "",
     .pages = screens_blocks_keys_wrong_pages, .page_count = 1, .settings = NULL, .setting_count = 0},
};

static const screenblock_page screens_blocks_pages[] = {
    {.name = "tonight", .title = "Tonight", .since = 1, .most = 12,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .sheet = "order tonight keys_now waits next_shift\nset coming later 1"},
    {.name = "night", .title = "One night", .since = 2, .most = 12,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .sheet = "order night_plan night_money"},
    {.name = "shifts", .title = "My shifts", .since = 3, .most = 12,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .sheet = "order my_shifts\nset my_shifts days 31"},
    {.name = "nights", .title = "Nights", .since = 4, .most = 12,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .sheet = "order month earlier_nights"},
    {.name = "bar", .title = "Bar", .since = 7, .most = 12,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .sheet = "order till_changes categories"},
    {.name = "group", .title = "Menu and prices", .since = 7, .most = 12,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .sheet = "order products"},
    {.name = "product", .title = "Menu and prices", .since = 8, .most = 12,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .sheet = "order product"},
    {.name = "knowhow", .title = "Know-how", .since = 10, .most = 12,
     .need = {.kind = SCREENBLOCK_OWN, .rule = SCREENBLOCK_ALL},
     .sheet = "order must_read articles"},
    {.name = "article", .title = "Know-how", .since = 12, .most = 12,
     .need = {.kind = SCREENBLOCK_OWN, .rule = SCREENBLOCK_ALL},
     .sheet = "order article"},
    {.name = "money_night", .title = "The money of this night", .since = 21, .most = 12,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .sheet = "order night_left night_money night_costs night_tips night_bar night_door"},
    {.name = "sold_night", .title = "What was sold", .since = 24, .most = 12,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .sheet = "order night_bar night_door"},
    {.name = "money_month", .title = "The money of this month", .since = 35, .most = 12,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .sheet = "order month_left month_nights month_lines month_below"},
    {.name = "posts", .title = "Posts", .since = 16, .most = 12,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .sheet = "order keys_wrong posts_waiting posts_not_sent posts_planned keys_fine"},
    {.name = "post", .title = "One post", .since = 16, .most = 12,
     .need = {.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL},
     .sheet = "order post post_approval"},
    {.name = "menu", .title = "More", .since = 5, .most = 40,
     .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL},
     .sheet = "order links"},
};

const screenblock_table screens_blocks = {
    .rows = screens_blocks_rows,
    .row_count = 35,
    .pages = screens_blocks_pages,
    .page_count = 15,
    .most = {.parts = 480, .kept = 24576, .drawn = 380},
};
