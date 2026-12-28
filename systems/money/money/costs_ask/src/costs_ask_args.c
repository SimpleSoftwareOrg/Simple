#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argday/argday.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/money/costs_ask/src/costs_ask_part.h"

bool costs_ask_known(costs_ask_work *work, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_KEEP_CONTROL, .before = "unknown argument: ",
                      .after = "."};
    (void)args_known(work->in->reader, &keys);
    return !args_failing(work->in->reader);
}

bool costs_ask_date(costs_ask_work *work, const char *name, int32_t *day) {
    args_field field = {.name = name, .missing = "from: required.",
                        .wrong = "from: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."};
    return argday_day_2000(work->in->reader, &field, day) == ARGS_GIVEN;
}

bool costs_ask_string(costs_ask_work *work, const char *name, core_str_t *value, const char *missing) {
    args_field field = {.name = name, .missing = missing, .wrong = "a text is wanted here."};
    return args_string(work->in->reader, &field, value) == ARGS_GIVEN;
}

bool costs_ask_flag(costs_ask_work *work, const char *name) {
    args_field field = {.name = name, .wrong = "confirm, about, none and ends are true or false."};
    bool value = false;
    return args_bool(work->in->reader, &field, &value) == ARGS_GIVEN && value;
}

bool costs_ask_hundredths(costs_ask_work *work, const char *name, int64_t high, int64_t *value) {
    args_field field = {.name = name, .wrong = "give a number from 0 with at most two decimals, within its limit.",
                        .high = high};
    return argnum_euro_7(work->in->reader, &field, value) == ARGS_GIVEN;
}

bool costs_ask_words(costs_ask_work *work, const char *name, uint32_t most, core_str_t *value) {
    args_field field = {.name = name, .wrong = "name and reason: plain text in one line."};
    if (argtext_printable(work->in->reader, &field, value) != ARGS_GIVEN) return false;
    if (value->len != 0 && value->len <= most) return true;
    args_fail_named(work->in->reader, name, ": too long or empty (a name has 48 bytes, a reason 200).");
    return false;
}

static uint32_t day_bit(const char *word) {
    static const char *const names[MONEY_COSTS_WEEKDAYS] = {"mon", "tue", "wed", "thu", "fri", "sat", "sun"};
    core_str_t given = {.ptr = word, .len = 3};
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        if (costs_words_same(given, core_str_from_cstr(names[day]))) return 1u << day;
    }
    return 0;
}

static uint8_t days_of(core_str_t value) {
    uint32_t days = 0;
    size_t at = 0;
    if (costs_words_same(value, core_str_from_cstr("all"))) return MONEY_COSTS_WEEKDAYS_ALL;
    while (at + 3 <= value.len) {
        uint32_t bit = day_bit(value.ptr + at);
        if (bit == 0 || (at + 3 < value.len && value.ptr[at + 3] != ',')) return 0;
        days |= bit;
        at += 4;
    }
    return at >= value.len ? (uint8_t)days : 0;
}

bool costs_ask_days(costs_ask_work *work, uint8_t *days) {
    core_str_t value = {0};
    *days = MONEY_COSTS_WEEKDAYS_ALL;
    if (!costs_ask_string(work, "days", &value, NULL)) return !args_failing(work->in->reader);
    *days = days_of(value);
    if (*days != 0) return true;
    args_fail(work->in->reader, "days: all, or a list such as fri,sat.");
    return false;
}

static const money_venue_event *named_event(const costs_ask_work *work, core_str_t name, size_t index) {
    const money_venue_event *event = money_venue_event_at(work->in->venue, index);
    if (event == NULL || costs_no_id(event->series)) return NULL;
    return costs_words_same(costs_words_stored(event->name, MONEY_VENUE_TEXT), name) ? event : NULL;
}

static uint32_t series_named(const costs_ask_work *work, core_str_t name, uint8_t series[MONEY_COSTS_ID_BYTES]) {
    uint32_t found = 0;
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP && found < 2; index++) {
        const money_venue_event *event = named_event(work, name, index);
        if (event == NULL || (found != 0 && costs_same_id(series, event->series))) continue;
        for (uint32_t byte = 0; byte < MONEY_COSTS_ID_BYTES; byte++) series[byte] = event->series[byte];
        found++;
    }
    return found;
}

bool costs_ask_series(costs_ask_work *work, uint8_t series[MONEY_COSTS_ID_BYTES]) {
    core_str_t name = {0};
    uint32_t found = 0;
    for (uint32_t byte = 0; byte < MONEY_COSTS_ID_BYTES; byte++) series[byte] = 0;
    if (!costs_ask_string(work, "kind", &name, NULL)) return !args_failing(work->in->reader);
    if (costs_words_same(name, core_str_from_cstr("all"))) return true;
    found = series_named(work, name, series);
    if (found == 1) return true;
    costs_ask_refuse_name(work, found == 0 ? "No event of a series in the calendar is called "
                                           : "Events of different series are called ", name);
    return false;
}
