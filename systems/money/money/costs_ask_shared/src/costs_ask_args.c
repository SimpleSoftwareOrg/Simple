#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argday/argday.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/money/costs_ask_shared/costs_ask_shared.h"
#include "systems/money/money/costs_words/costs_words.h"

enum { COSTS_ASK_DAYS_AHEAD = 400, COSTS_ASK_YEAR_DIGITS = 4, COSTS_ASK_DAY_LETTERS = 3 };

bool costs_ask_known(costs_ask_work *work, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_KEEP_CONTROL, .before = "unknown argument: ",
                      .after = "."};
    args_known(work->input->reader, &keys);
    return !args_failing(work->input->reader);
}

static void refuse_far(costs_ask_work *work, int32_t day) {
    char words[96];
    core_buf_t far;
    size_t year = 0;
    CORE_BUF_START(&far, words);
    costs_words_text(&far, "from: a day in ");
    year = core_buf_len(&far) + COSTS_ASK_YEAR_DIGITS;
    costs_words_day(&far, day);
    core_buf_truncate(&far, year);
    costs_words_text(&far, " is far ahead; is the year right?");
    args_fail(work->input->reader, words);
}

bool costs_ask_date(costs_ask_work *work, const char *name, int32_t *day) {
    args_field field = {.name = name, .missing = "from: required.",
                        .wrong = "from: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."};
    if (argday_day_2000(work->input->reader, &field, day) != ARGS_GIVEN) return false;
    if (work->back || (int64_t)*day - work->input->today <= COSTS_ASK_DAYS_AHEAD) return true;
    refuse_far(work, *day);
    return false;
}

bool costs_ask_string(costs_ask_work *work, const char *name, core_str_t *value, const char *missing) {
    args_field field = {.name = name, .missing = missing, .wrong = "a text is wanted here."};
    return args_string(work->input->reader, &field, value) == ARGS_GIVEN;
}

bool costs_ask_flag(costs_ask_work *work, const char *name) {
    args_field field = {.name = name, .wrong = "confirm, take_back, about, none and ends are true or false."};
    bool value = false;
    return args_bool(work->input->reader, &field, &value) == ARGS_GIVEN && value;
}

bool costs_ask_hundredths(costs_ask_work *work, const char *name, int64_t high, int64_t *value) {
    args_field field = {.name = name, .wrong = "give a number from 0 with at most two decimals, within its limit.",
                        .high = high};
    return argnum_euro_7(work->input->reader, &field, value) == ARGS_GIVEN;
}

bool costs_ask_words(costs_ask_work *work, const char *name, uint32_t most, core_str_t *value) {
    args_field field = {.name = name, .wrong = "name and reason: plain text in one line, a name of 1 to 48 bytes, "
                                               "a reason of 1 to 200.",
                        .low = 1, .high = most};
    return argtext_printable(work->input->reader, &field, value) == ARGS_GIVEN;
}

static uint32_t day_bit(const char *word) {
    static const char *const names[MONEY_COSTS_WEEKDAYS] = {"mon", "tue", "wed", "thu", "fri", "sat", "sun"};
    core_str_t given = {.ptr = word, .len = COSTS_ASK_DAY_LETTERS};
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        if (costs_words_same(given, core_str_from_cstr(names[day]))) return 1u << day;
    }
    return 0;
}

static uint8_t days_of(core_str_t value) {
    uint32_t days = 0;
    size_t offset = 0;
    if (costs_words_same(value, core_str_from_cstr("all"))) return MONEY_COSTS_WEEKDAYS_ALL;
    while (offset + COSTS_ASK_DAY_LETTERS <= value.len) {
        uint32_t bit = day_bit(value.ptr + offset);
        if (bit == 0 || (offset + COSTS_ASK_DAY_LETTERS < value.len && value.ptr[offset + COSTS_ASK_DAY_LETTERS] != ',')) return 0;
        days |= bit;
        offset += COSTS_ASK_DAY_LETTERS + 1u;
    }
    return offset >= value.len ? (days & UINT8_MAX) : 0;
}

bool costs_ask_days(costs_ask_work *work, uint8_t *days) {
    core_str_t value = {0};
    *days = MONEY_COSTS_WEEKDAYS_ALL;
    if (!costs_ask_string(work, "days", &value, NULL)) return !args_failing(work->input->reader);
    *days = days_of(value);
    if (*days != 0) return true;
    args_fail(work->input->reader, "days: all, or a list such as fri,sat.");
    return false;
}
