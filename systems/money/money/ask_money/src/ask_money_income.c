#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argnum/argnum.h"
#include "systems/money/money/ask_money/src/ask_money_glue.h"

static const char *const ask_money_income_names[] = {"date", "bar", "door", "visitors"};

static const args_field ask_money_past_night_field = {
    .name = "date", .missing = "date: required.",
    .wrong = "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0, .high = 0};

static const args_field ask_money_bar_income_field = {
    .name = "bar", .missing = "bar: required.",
    .wrong = "bar: give euro as a number from 0 to 1000000 with at most two decimals.", .bad = NULL, .low = 0,
    .high = ASK_MONEY_CENTS_MAX};

static const args_field ask_money_door_income_field = {
    .name = "door", .missing = "door: required.",
    .wrong = "door: give euro as a number from 0 to 1000000 with at most two decimals.", .bad = NULL, .low = 0,
    .high = ASK_MONEY_CENTS_MAX};

static const args_field ask_money_visitors_field = {
    .name = "visitors", .missing = NULL, .wrong = "visitors: give a whole number from 1 to 100000.", .bad = NULL,
    .low = 1, .high = MONEY_NIGHT_MAX_VISITORS};

_Static_assert(ASK_MONEY_CENTS_MAX == MONEY_NIGHT_MAX_CENTS, "the tool limit is the limit of a night");

static bool ask_money_income_read(const ask_money_run *run, money_sales_night_income *income) {
    int64_t visitors = 0;
    if (!ask_money_known(run, ask_money_income_names, sizeof ask_money_income_names / sizeof ask_money_income_names[0])) return false;
    if (argday_day_2000(run->reader, &ask_money_past_night_field, &income->night) != ARGS_GIVEN) return false;
    if (argnum_euro_7(run->reader, &ask_money_bar_income_field, &income->bar_cents) != ARGS_GIVEN) return false;
    if (argnum_euro_7(run->reader, &ask_money_door_income_field, &income->door_cents) != ARGS_GIVEN) return false;
    if (args_i64(run->reader, &ask_money_visitors_field, &visitors) == ARGS_FAILED) return false;
    if (core_narrow_u32((uint64_t)visitors, &income->visitors)) return true;
    args_fail(run->reader, ask_money_visitors_field.wrong);
    return false;
}

void ask_money_income(const ask_money_run *run) {
    money_sales_night_income income = {.call = *run->call};
    if (!ask_money_income_read(run, &income)) {
        ask_money_refuse(run);
    } else if (ask_money_emit_money_sales_put_night_income(run->out, &income, 0) != NULL) {
        ev_commit(run->out);
    }
}
