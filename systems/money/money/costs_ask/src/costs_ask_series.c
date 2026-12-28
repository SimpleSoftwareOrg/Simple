#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_ask/src/costs_ask_part.h"

enum { COSTS_ASK_DIGITS = 8, COSTS_ASK_SERIES_SHOWN = 16 };

typedef struct costs_ask_series_found {
    uint32_t count;
    uint8_t series[COSTS_ASK_SERIES_SHOWN][MONEY_COSTS_ID_BYTES];
    int32_t newest[COSTS_ASK_SERIES_SHOWN];
} costs_ask_series_found;

typedef bool (*costs_ask_fits)(const money_venue_event *event, core_str_t given);

static bool fits_name(const money_venue_event *event, core_str_t given) {
    return costs_words_same(costs_words_stored(event->name, MONEY_VENUE_TEXT), given);
}

static void digits_of(const uint8_t *series, char digits[COSTS_ASK_DIGITS]) {
    static const char hex[] = "0123456789abcdef";
    for (uint32_t index = 0; index < COSTS_ASK_DIGITS; index++) {
        uint32_t byte = series[index / 2u];
        digits[index] = hex[index % 2u == 0 ? byte >> 4 : byte & 15u];
    }
}

static bool fits_digits(const money_venue_event *event, core_str_t given) {
    char digits[COSTS_ASK_DIGITS];
    if (given.len != COSTS_ASK_DIGITS) return false;
    digits_of(event->series, digits);
    return costs_words_same((core_str_t){.ptr = digits, .len = COSTS_ASK_DIGITS}, given);
}

static uint32_t place_of(const costs_ask_series_found *found, const uint8_t *series) {
    for (uint32_t index = 0; index < found->count; index++) {
        if (costs_same_id(found->series[index], series)) return index;
    }
    return found->count;
}

static void note_event(costs_ask_series_found *found, const money_venue_event *event) {
    uint32_t place = place_of(found, event->series);
    int32_t night = money_venue_event_night(event);
    if (place >= COSTS_ASK_SERIES_SHOWN) return;
    if (place == found->count) {
        memcpy(found->series[place], event->series, MONEY_COSTS_ID_BYTES);
        found->newest[place] = night;
        found->count++;
    }
    if (night > found->newest[place]) found->newest[place] = night;
}

static bool series_fits(const costs_ask_work *work, const uint8_t *series, costs_ask_fits fits, core_str_t given) {
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *event = money_venue_event_at(work->input->venue, index);
        if (event != NULL && costs_same_id(event->series, series) && fits(event, given)) return true;
    }
    return false;
}

static void find(const costs_ask_work *work, costs_ask_fits fits, core_str_t given, costs_ask_series_found *found) {
    *found = (costs_ask_series_found){0};
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *event = money_venue_event_at(work->input->venue, index);
        if (event == NULL || costs_no_id(event->series)) continue;
        if (series_fits(work, event->series, fits, given)) note_event(found, event);
    }
}

static void refuse_many(costs_ask_work *work, core_str_t given, const costs_ask_series_found *found) {
    costs_ask_refuse_name(work, "events of different series are called ", given);
    costs_words_text(work->text, " Give one of these 8 digits as kind:");
    for (uint32_t index = 0; index < found->count; index++) {
        char digits[COSTS_ASK_DIGITS + 1] = {0};
        digits_of(found->series[index], digits);
        costs_words_text(work->text, "\n");
        costs_words_text(work->text, digits);
        costs_words_text(work->text, ", newest event ");
        costs_words_day(work->text, found->newest[index]);
    }
}

bool costs_ask_series(costs_ask_work *work, uint8_t series[MONEY_COSTS_ID_BYTES]) {
    core_str_t name = {0};
    costs_ask_series_found found;
    memset(series, 0, MONEY_COSTS_ID_BYTES);
    if (!costs_ask_string(work, "kind", &name, NULL)) return !args_failing(work->input->reader);
    if (costs_words_same(name, core_str_from_cstr("all"))) return true;
    find(work, fits_name, name, &found);
    if (found.count == 0) find(work, fits_digits, name, &found);
    if (found.count == 1) {
        memcpy(series, found.series[0], MONEY_COSTS_ID_BYTES);
        return true;
    }
    if (found.count == 0) costs_ask_refuse_name(work, "no event of a series in the calendar is called ", name);
    else refuse_many(work, name, &found);
    return false;
}
