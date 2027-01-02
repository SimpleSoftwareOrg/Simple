#include "systems/front/system/front_press.h"

enum { PRESS_AT_MONEY = 2, PRESS_AT_FRONT = 4, PRESS_AT_TRADE = 5, PRESS_AT_HOUSE = 6, PRESS_AT_POSTING = 7, PRESS_AT_SCREENS = 9,
       PRESS_REASON_BYTES = 200 };

static const pressfields_hint press_read_hints[] = {{.argument = "article", .filled = PRESSFIELDS_THING, .least = 1},
                                                    {.argument = "version", .filled = PRESSFIELDS_SEEN, .least = 1}};

static const pressfields_hint press_income_hints[] = {{.argument = "date", .kind = PRESSFIELDS_DAY},
                                                      {.argument = "bar", .kind = PRESSFIELDS_MONEY}, {.argument = "door", .kind = PRESSFIELDS_MONEY}};

static const pressfields_hint press_cost_hints[] = {
    {.argument = "line", .read = "money.list_costs"}, {.argument = "date", .kind = PRESSFIELDS_DAY},
    {.argument = "month", .kind = PRESSFIELDS_MONTH}, {.argument = "amount", .kind = PRESSFIELDS_MONEY},
    {.argument = "reason", .byte_limit = PRESS_REASON_BYTES}, {.argument = "moved_from", .filled = PRESSFIELDS_SERVER},
    {.argument = "moved_event", .filled = PRESSFIELDS_SERVER}, {.argument = "take_back", .filled = PRESSFIELDS_SERVER},
    {.argument = "confirm", .filled = PRESSFIELDS_SERVER}, {.argument = "seen", .filled = PRESSFIELDS_SERVER}};

static const pressfields_hint press_keep_hints[] = {{.argument = "reason", .filled = PRESSFIELDS_SERVER},
                                                    {.argument = "confirm", .filled = PRESSFIELDS_SERVER}, {.argument = "seen", .filled = PRESSFIELDS_SERVER}};

static const pressfields_hint press_free_hints[] = {{.argument = "date", .kind = PRESSFIELDS_DAY},
                                                    {.argument = "reason", .byte_limit = PRESS_REASON_BYTES}};

static const pressfields_hint press_gap_hints[] = {
    {.argument = "month", .kind = PRESSFIELDS_MONTH}, {.argument = "answers", .kind = PRESSFIELDS_ROWS},
    {.argument = "answers", .cell = "place", .flags = PRESSFIELDS_HINT_ROW_ID}, {.argument = "answers", .cell = "amount", .kind = PRESSFIELDS_MONEY},
    {.argument = "answers", .cell = "label", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "answers", .cell = "unit", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "vat", .kind = PRESSFIELDS_NOT_HERE},
    {.argument = "answers", .cell = "asks_vat", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "answers", .cell = "hint", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "reason", .byte_limit = PRESS_REASON_BYTES}, {.argument = "confirm", .filled = PRESSFIELDS_SERVER},
    {.argument = "seen", .filled = PRESSFIELDS_SERVER}};

static const pressfields_hint press_till_day_hints[] = {
    {.argument = "date", .kind = PRESSFIELDS_DAY}, {.argument = "confirm", .filled = PRESSFIELDS_SERVER},
    {.argument = "seen", .filled = PRESSFIELDS_SERVER}};

const front_press_name front_press_names[FRONT_PRESS_RULES] = {
    {.family = FRONT_PRESS_KNOWHOW, .action = FRONT_PRESS_KNOWHOW_READ, .deed = "knowhow.read", .tool = "mark_knowhow_read",
     .opened = FRONT_PRESS_AT_ONCE, .hints = press_read_hints, .hint_count = 2,
     .why = "It is the person's own mark, and saying it twice changes nothing."},
    {.family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_APPROVE, .deed = "posting.approve", .tool = "posting_approve",
     .opened = FRONT_PRESS_OWN_QUESTION, .why = "The question shows the whole post, and the yes counts for that text only."},
    {.family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_SCHEDULE, .deed = "posting.schedule", .tool = "posting_schedule",
     .why = "Closed: it posts to the outside."},
    {.family = FRONT_PRESS_NOTIFICATIONS, .action = FRONT_PRESS_NOTIFICATIONS_DONE, .deed = "notifications.mark_done",
     .tool = "mark_notification_done", .why = "Closed: no page asks for it yet, and it cannot be taken back."},
    {.family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_SET_INCOME, .deed = "money.set_income", .tool = "set_night_income",
     .opened = FRONT_PRESS_ASKED, .says_why = true, .hints = press_income_hints,
     .hint_count = sizeof press_income_hints / sizeof press_income_hints[0],
     .why = "Only owners, it stays in this system, and entering it again corrects it."},
    {.family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_SET_COST, .deed = "money.set_cost", .tool = "set_cost",
     .opened = FRONT_PRESS_ASKED, .says_why = true, .hints = press_cost_hints,
     .hint_count = sizeof press_cost_hints / sizeof press_cost_hints[0],
     .why = "Only owners, it stays in this system, and entering it again corrects it. Taking an entry away stays with Claude."},
    {.family = FRONT_PRESS_SCREENS, .action = FRONT_PRESS_SCREENS_KEEP, .deed = "screens.keep", .tool = "keep_screen",
     .opened = FRONT_PRESS_ASKED, .says_why = true, .hints = press_keep_hints,
     .hint_count = sizeof press_keep_hints / sizeof press_keep_hints[0],
     .why = "Only owners, one step back takes it away again, and a new page is kept only by a press."},
    {.family = FRONT_PRESS_SCREENS, .action = FRONT_PRESS_SCREENS_DROP, .deed = "screens.drop", .tool = "drop_screen_try",
     .opened = FRONT_PRESS_ASKED, .why = "Only owners, only a try that waits, and what stands does not change."},
    {.family = FRONT_PRESS_SALES, .action = FRONT_PRESS_SALES_SET_FREE, .deed = "sales.set_free", .tool = "set_free_entrances",
     .opened = FRONT_PRESS_ASKED, .says_why = true, .hints = press_free_hints,
     .hint_count = sizeof press_free_hints / sizeof press_free_hints[0],
     .why = "Only changes how visitors are counted, and entering it again corrects it."},
    {.family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_ANSWER_COST_GAP, .deed = "money.answer_cost_gap", .tool = "answer_cost_gap",
     .opened = FRONT_PRESS_ASKED, .says_why = true, .hints = press_gap_hints,
     .hint_count = sizeof press_gap_hints / sizeof press_gap_hints[0],
     .why = "Only owners, it stays in this system, and answering corrects the missing cost entries of that month."},
    {.family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_FILL_COSTS, .deed = "money.fill_costs", .tool = "fill_costs",
     .opened = FRONT_PRESS_ASKED, .says_why = true,
     .why = "Only owners, it stays in this system, and saving fills missing costs of that month."},
    {.family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_SET_TILL_DAY, .deed = "money.set_till_day", .tool = "set_till_day",
     .opened = FRONT_PRESS_ASKED, .hints = press_till_day_hints,
     .hint_count = sizeof press_till_day_hints / sizeof press_till_day_hints[0],
     .why = "Only owners, and it changes whether a day with sales counts as a night."}};

const press_state front_press_initial = {
    .settings = {.row_count = FRONT_PRESS_RULES, .book_cap = FRONT_PRESS_BOOK, .open_cap = FRONT_PRESS_OPEN,
                 .timeout_s = PRESS_DEFAULT_TIMEOUT_S,
                 .rows = {
                     {.address = {PRESS_AT_HOUSE, 1}, .family = FRONT_PRESS_KNOWHOW, .action = FRONT_PRESS_KNOWHOW_READ, .tool = 12, .at_once = 1},
                     {.address = {PRESS_AT_POSTING, 1}, .family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_APPROVE, .tool = 3},
                     {.address = {PRESS_AT_POSTING, 1}, .family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_SCHEDULE, .tool = 7},
                     {.address = {PRESS_AT_FRONT, 1}, .family = FRONT_PRESS_NOTIFICATIONS, .action = FRONT_PRESS_NOTIFICATIONS_DONE, .tool = 1},
                     {.address = {PRESS_AT_MONEY, 1}, .family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_SET_INCOME, .tool = 11},
                     {.address = {PRESS_AT_MONEY, 1}, .family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_SET_COST, .tool = 20},
                     {.address = {PRESS_AT_SCREENS, 1}, .family = FRONT_PRESS_SCREENS, .action = FRONT_PRESS_SCREENS_KEEP, .tool = 4},
                     {.address = {PRESS_AT_SCREENS, 1}, .family = FRONT_PRESS_SCREENS, .action = FRONT_PRESS_SCREENS_DROP, .tool = 7},
                     {.address = {PRESS_AT_TRADE, 1}, .family = FRONT_PRESS_SALES, .action = FRONT_PRESS_SALES_SET_FREE, .tool = 11},
                     {.address = {PRESS_AT_MONEY, 1}, .family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_ANSWER_COST_GAP, .tool = 23},
                     {.address = {PRESS_AT_MONEY, 1}, .family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_FILL_COSTS, .tool = 22},
                     {.address = {PRESS_AT_MONEY, 1}, .family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_SET_TILL_DAY, .tool = 24}}},
    .book = {.book_cap = FRONT_PRESS_BOOK, .open_cap = FRONT_PRESS_OPEN, .timeout_s = PRESS_DEFAULT_TIMEOUT_S}};
