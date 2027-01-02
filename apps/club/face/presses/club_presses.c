#include "apps/club/face/presses/club_presses.h"

enum { INCOME_NEEDS = 3, INCOME_MAY = 1, INCOME_MONEY = 1 << 1 | 1 << 2, INCOME_DAYS = 1 << 0,
       COST_NEEDS = 1, COST_MAY = 10, COST_MONEY = 1 << 4, COST_DAYS = 1 << 1,
       FREE_NEEDS = 2, FREE_MAY = 1, FREE_DAYS = 1 << 0,
       GAP_NEEDS = 2, GAP_MAY = 3, GAP_DAYS = 1 << 0, GAP_IDS = 1 << 1, GAP_LISTS = 1 << 3,
       FILL_NEEDS = 0, FILL_MAY = 4, FILL_LISTS = 1 << 0 | 1 << 1 | 1 << 2,
       TILL_DAY_NEEDS = 2, TILL_DAY_DAYS = 1 << 0 };

static const char *const presses_read[] = {"article", "version"};
static const char *const presses_income[] = {"date", "bar", "door", "visitors"};
static const char *const presses_cost[] = {"line", "date", "month", "event", "amount", "number", "vat", "paid", "estimated", "part", "reason"};
static const char *const presses_free[] = {"date", "people", "reason"};
static const char *const presses_gap[] = {"month", "gap", "usual", "answers", "reason"};
static const char *const presses_fill[] = {"nights", "lines", "bills", "reason"};
static const char *const presses_till_day[] = {"date", "only_till"};

static const screendoc_at_once presses_read_once = {
    .read = "knowhow.get", .list = "text", .words = "words", .state = "confirm", .done = "read", .done_word = "Done"};

static const screendoc_answer presses_till_answer = {.flag = "only_till", .when_true = "Only the till", .when_false = "It was a night"};

const screendoc_press club_presses[CLUB_PRESSES] = {
    {.name = "knowhow.read", .takes = presses_read, .word = "I have read this", .at_once = &presses_read_once, .take_count = 2, .fields = true},
    {.name = "money.set_income", .takes = presses_income, .word = "Save the income", .take_count = INCOME_NEEDS, .may_count = INCOME_MAY,
     .money = INCOME_MONEY, .days = INCOME_DAYS, .fields = true},
    {.name = "money.set_cost", .takes = presses_cost, .word = "Save the cost", .take_count = COST_NEEDS, .may_count = COST_MAY,
     .money = COST_MONEY, .days = COST_DAYS, .fields = true},
    {.name = "sales.set_free", .takes = presses_free, .word = "Save the free entrances", .take_count = FREE_NEEDS, .may_count = FREE_MAY,
     .days = FREE_DAYS, .fields = true},
    {.name = "money.answer_cost_gap", .takes = presses_gap, .word = "Save", .take_count = GAP_NEEDS, .may_count = GAP_MAY,
     .days = GAP_DAYS, .ids = GAP_IDS, .lists = GAP_LISTS, .fields = true},
    {.name = "money.fill_costs", .takes = presses_fill, .word = "Save", .take_count = FILL_NEEDS, .may_count = FILL_MAY,
     .lists = FILL_LISTS, .fields = true},
    {.name = "money.set_till_day", .takes = presses_till_day, .answer = &presses_till_answer, .word = "Save the day", .take_count = TILL_DAY_NEEDS,
     .days = TILL_DAY_DAYS, .fields = true}};
