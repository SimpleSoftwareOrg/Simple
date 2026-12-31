#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argnum/argnum.h"
#include "systems/money/money/costs_enter/src/costs_enter_part.h"

enum { COSTS_ENTER_HUNDREDTHS_OF_ONE = 100, COSTS_ENTER_HUNDREDTHS_PER_QUARTER = COSTS_ENTER_HUNDREDTHS_OF_ONE / MONEY_COSTS_QUARTERS };

static bool failing(const costs_enter_call *call) {
    return args_failing(call->work.input->reader);
}

static bool given(const costs_enter_call *call, const char *name) {
    return args_value(call->work.input->reader, name) != NULL;
}

static bool fail(costs_enter_call *call, const char *words) {
    args_fail(call->work.input->reader, words);
    return false;
}

static bool read_month(costs_enter_call *call, const char *name, int32_t *day) {
    args_field field = {.name = name, .missing = "month: required, as YYYY-MM.",
                        .wrong = "a month as YYYY-MM, between 2000-01 and 2099-12."};
    if (argday_month(call->work.input->reader, &field, day) != ARGS_GIVEN) return false;
    if (*day >= MONEY_NIGHT_MIN && *day <= MONEY_NIGHT_MAX) return true;
    return fail(call, field.wrong);
}

static bool read_day(costs_enter_call *call, const char *name, int32_t *day) {
    args_field field = {.name = name, .missing = "date: required, the night as YYYY-MM-DD.",
                        .wrong = "a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."};
    return argday_day_2000(call->work.input->reader, &field, day) == ARGS_GIVEN;
}

static bool read_night(costs_enter_call *call, const char *name, int32_t *day) {
    return call->how == MONEY_COSTS_PER_MONTH ? read_month(call, name, day) : read_day(call, name, day);
}

static bool read_when(costs_enter_call *call) {
    bool monthly = call->how == MONEY_COSTS_PER_MONTH;
    if (monthly && given(call, "date")) return fail(call, "this line is per month: give month, not date.");
    if (!monthly && given(call, "month")) return fail(call, "this line is not per month: give date, not month.");
    if (!read_night(call, monthly ? "month" : "date", &call->night)) return false;
    call->said.day = call->night;
    call->moved = given(call, "moved_from");
    if (!call->moved && given(call, "moved_event")) return fail(call, "moved_event: only with moved_from.");
    return !call->moved || read_night(call, "moved_from", &call->moved_from);
}

static bool read_part(costs_enter_call *call) {
    args_field field = {.name = "part", .wrong = "part: a whole number from 0 to 255.", .low = 0, .high = UINT8_MAX};
    int64_t part = args_i64_or(call->work.input->reader, &field, 0);
    if (failing(call)) return false;
    if (part < 0 || !core_narrow_u8((uint64_t)part, &call->said.part)) return fail(call, field.wrong);
    return true;
}

static bool read_texts(costs_enter_call *call) {
    if (given(call, "event") && !costs_ask_string(&call->work, "event", &call->event_given, NULL)) return false;
    if (given(call, "moved_event") && !costs_ask_string(&call->work, "moved_event", &call->moved_event, NULL)) return false;
    if (given(call, "reason") && !costs_ask_words(&call->work, "reason", MONEY_COSTS_REASON_MAX, &call->reason)) return false;
    return !failing(call);
}

static bool read_amount(costs_enter_call *call) {
    args_field field = {.name = "amount", .wrong = "amount: euro with at most two decimals, up to 10000000.",
                        .low = -MONEY_COSTS_CENTS_MAX, .high = MONEY_COSTS_CENTS_MAX};
    args_rc given_as = argnum_amount_12(call->work.input->reader, &field, &call->said.amount_cents);
    call->has_amount = given_as == ARGS_GIVEN;
    return given_as != ARGS_FAILED;
}

static bool read_number(costs_enter_call *call) {
    int64_t hundredths = 0;
    if (!given(call, "number")) return true;
    if (!costs_ask_hundredths(&call->work, "number",
                              (int64_t)(MONEY_COSTS_NUMBER_MAX / MONEY_COSTS_QUARTERS) * COSTS_ENTER_HUNDREDTHS_OF_ONE, &hundredths))
        return false;
    if (hundredths % COSTS_ENTER_HUNDREDTHS_PER_QUARTER != 0) return fail(call, "number: whole quarters, such as 2.5.");
    call->said.number = core_at_most_u32((uint64_t)(hundredths / COSTS_ENTER_HUNDREDTHS_PER_QUARTER),
                                         MONEY_COSTS_NUMBER_MAX);
    call->said.has_number = 1;
    return true;
}

static bool read_vat(costs_enter_call *call) {
    int64_t vat = 0;
    if (!given(call, "vat")) return fail(call, "vat: required, the percent contained in the amount, 0 for none.");
    if (!costs_ask_hundredths(&call->work, "vat", MONEY_COSTS_VAT_MAX, &vat)) return false;
    call->said.vat = core_at_most_u16((uint64_t)vat, MONEY_COSTS_VAT_MAX);
    return true;
}

bool costs_enter_read_paid(costs_enter_call *call) {
    core_str_t paid = {0};
    if (!given(call, "paid")) return true;
    if (!costs_ask_string(&call->work, "paid", &paid, NULL)) return false;
    if (costs_words_same(paid, core_str_from_cstr("cash"))) call->said.paid = MONEY_COSTS_PAID_CASH;
    else if (costs_words_same(paid, core_str_from_cstr("bank"))) call->said.paid = MONEY_COSTS_PAID_BANK;
    else return fail(call, "paid: cash or bank, or leave it out.");
    return true;
}

static bool read_figures(costs_enter_call *call) {
    args_field estimated = {.name = "estimated", .wrong = "confirm, take_back and estimated are true or false."};
    bool about;
    if (!read_amount(call) || !read_number(call) || !read_vat(call) || !costs_enter_read_paid(call)) return false;
    about = args_bool_or(call->work.input->reader, &estimated, false);
    call->said.state = about ? MONEY_COSTS_ENTRY_ESTIMATED : MONEY_COSTS_ENTRY_REAL;
    if (!call->has_amount && call->said.has_number == 0)
        return fail(call, "give amount, or number (people; hours for a line per hour).");
    return !failing(call);
}

static bool only_the_place(costs_enter_call *call) {
    static const char *const names[] = {"amount", "number", "vat", "paid", "estimated", "moved_from"};
    for (uint32_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (given(call, names[index]))
            return fail(call, "take_back: name only the entry (line, date or month, event, part), no new values.");
    }
    call->said.state = MONEY_COSTS_ENTRY_TAKEN_BACK;
    return true;
}

bool costs_enter_read(costs_enter_call *call) {
    if (failing(call) || !read_when(call) || !read_part(call) || !read_texts(call)) return false;
    return call->work.back ? only_the_place(call) : read_figures(call);
}
