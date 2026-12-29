#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_enter/src/costs_enter_part.h"

static const money_venue_event *calendar_of(const costs_enter_call *call, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    return money_venue_event_of(call->work.input->venue, event);
}

static void digits_of(const uint8_t *event, char digits[COSTS_ENTER_DIGITS]) {
    static const char hex[] = "0123456789abcdef";
    for (uint32_t index = 0; index < COSTS_ENTER_DIGITS; index++) {
        uint32_t byte = event[index / 2u];
        digits[index] = hex[index % 2u == 0 ? byte >> 4 : byte & 15u];
    }
}

void costs_enter_digits(core_buf_t *text, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    char digits[COSTS_ENTER_DIGITS];
    digits_of(event, digits);
    core_buf_put(text, digits, COSTS_ENTER_DIGITS);
}

bool costs_enter_digits_are(const uint8_t event[MONEY_COSTS_ID_BYTES], core_str_t given) {
    char digits[COSTS_ENTER_DIGITS];
    digits_of(event, digits);
    return costs_words_same((core_str_t){.ptr = digits, .len = COSTS_ENTER_DIGITS}, given);
}

static core_str_t given_here(const costs_enter_call *call) {
    return call->at_source ? call->moved_event : call->event_given;
}

static bool fits(const costs_enter_call *call, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    core_str_t given = given_here(call);
    const money_venue_event *known = calendar_of(call, event);
    if (given.len == 0) return true;
    if (known != NULL && costs_words_same(costs_words_stored(known->name, MONEY_VENUE_TEXT), given)) return true;
    return costs_enter_digits_are(event, given);
}

void costs_enter_choice(costs_enter_call *call, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    const money_venue_event *known = calendar_of(call, event);
    costs_words_text(call->work.text, "\n");
    costs_enter_digits(call->work.text, event);
    costs_words_text(call->work.text, " ");
    if (known != NULL) core_buf_put_str(call->work.text, costs_words_stored(known->name, MONEY_VENUE_TEXT));
    else costs_words_text(call->work.text, "an event no longer in the calendar");
}

static void ask_which(costs_enter_call *call) {
    costs_ask_refuse(&call->work, call->at_source
                                      ? "more than one event fits. Give moved_event, by name or by these 8 digits:"
                                      : "more than one event fits. Give event, by name or by these 8 digits:");
}

static void gather(costs_enter_call *call, int32_t night) {
    const costs_ask_in *input = call->work.input;
    costs_night_input night_input = {.book = input->book, .venue = input->venue, .sales = input->sales,
                                     .picked = &call->room->picked, .day = night};
    costs_night_list list = {.place = call->room->places, .cap = COSTS_ENTER_PLACES};
    costs_night_pick(input->book, night, &call->room->picked);
    call->room->n_places = costs_night_places(&night_input, &call->room->night, call->line, &list);
    if (call->room->n_places > COSTS_ENTER_PLACES) call->room->n_places = COSTS_ENTER_PLACES;
}

typedef struct entry_search {
    const costs_entry *found;
    uint32_t count;
} entry_search;

static bool on_night(const costs_enter_call *call, const money_costs_entry_set *said, int32_t night) {
    if (call->how != MONEY_COSTS_PER_PERSON_EVENT) return said->day == night;
    for (size_t index = 0; index < call->room->n_places; index++) {
        const costs_night_place *place = &call->room->places[index];
        if (place->part == said->part && costs_same_id(place->event, said->event)) return true;
    }
    return false;
}

static bool stands_at(const costs_enter_call *call, const money_costs_entry_set *said, int32_t night) {
    if (said->line != call->line || said->part != call->said.part || !on_night(call, said, night)) return false;
    return fits(call, said->event) && costs_entry_living(call->work.input->book, call->line, said->fact) != NULL;
}

static entry_search search(costs_enter_call *call, int32_t night) {
    const costs_book *book = call->work.input->book;
    entry_search found = {.count = 0};
    if (call->how == MONEY_COSTS_PER_PERSON_EVENT) gather(call, night);
    for (uint32_t index = 0; index < book->n_entries && index < COSTS_ENTRIES_CAP; index++) {
        if (!stands_at(call, &book->entry[index].said, night)) continue;
        found.found = &book->entry[index];
        found.count++;
    }
    return found;
}

static bool named(costs_enter_call *call, int32_t night, const costs_entry **entry) {
    entry_search found = search(call, night);
    const costs_book *book = call->work.input->book;
    *entry = found.found;
    if (found.count == 1) return true;
    if (found.count == 0) {
        costs_ask_refuse(&call->work, "nothing is entered for this line, night and part. Nothing changed.");
        costs_enter_put_events(call);
        return false;
    }
    ask_which(call);
    for (uint32_t index = 0; index < book->n_entries && index < COSTS_ENTRIES_CAP; index++) {
        if (stands_at(call, &book->entry[index].said, night)) costs_enter_choice(call, book->entry[index].said.event);
    }
    return false;
}

static bool refuse_no_event(costs_enter_call *call) {
    costs_ask_refuse(&call->work, "this line is per event, and that night has no such event. Nothing changed.");
    costs_enter_put_events(call);
    return false;
}

static bool refuse_events(costs_enter_call *call) {
    const costs_night_scratch *night = &call->room->night;
    ask_which(call);
    for (uint32_t index = 0; index < night->n_events; index++) {
        if (fits(call, night->events[index].event)) costs_enter_choice(call, night->events[index].event);
    }
    return false;
}

static uint32_t events_that_fit(const costs_enter_call *call, uint32_t upto, uint32_t *which) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < upto; index++) {
        if (!fits(call, call->room->night.events[index].event)) continue;
        *which = index;
        count++;
    }
    return count;
}

static bool stored_event(costs_enter_call *call) {
    entry_search found = search(call, call->night);
    if (found.count != 1) return refuse_no_event(call);
    memcpy(call->said.event, found.found->said.event, MONEY_COSTS_ID_BYTES);
    return true;
}

static bool choose_event(costs_enter_call *call) {
    uint32_t which = 0;
    uint32_t count;
    gather(call, call->night);
    count = events_that_fit(call, call->room->night.n_live, &which);
    if (count == 0) count = events_that_fit(call, call->room->night.n_events, &which);
    if (count > 1) return refuse_events(call);
    if (count == 0) return stored_event(call);
    memcpy(call->said.event, call->room->night.events[which].event, MONEY_COSTS_ID_BYTES);
    return true;
}

static bool take_place_of(costs_enter_call *call, int32_t night) {
    if (!named(call, night, &call->old)) return false;
    call->said.replaces = call->old->said.fact;
    return true;
}

static bool place_taken_back(costs_enter_call *call) {
    if (!take_place_of(call, call->night)) return false;
    memcpy(call->said.event, call->old->said.event, MONEY_COSTS_ID_BYTES);
    call->said.day = call->old->said.day;
    return true;
}

static uint32_t holder_there(const costs_enter_call *call) {
    costs_place place = {.line = call->line, .day = call->night, .part = call->said.part};
    memcpy(place.event, call->said.event, sizeof place.event);
    return costs_entry_holder(call->work.input->book, &place);
}

static bool place_moved(costs_enter_call *call) {
    bool found;
    call->at_source = true;
    found = take_place_of(call, call->moved_from);
    call->at_source = false;
    if (!found) return false;
    if (call->moved_from != call->night) return true;
    costs_ask_refuse(&call->work, "moved_from is the same night as date. Nothing changed.");
    return false;
}

static void note_holder(costs_enter_call *call) {
    uint32_t holder = holder_there(call);
    if (call->moved || holder == 0) return;
    call->old = costs_entry_living(call->work.input->book, call->line, holder);
    call->said.replaces = holder;
}

bool costs_enter_place(costs_enter_call *call) {
    bool per_event = call->how == MONEY_COSTS_PER_PERSON_EVENT;
    if (!per_event && (call->event_given.len != 0 || call->moved_event.len != 0)) {
        costs_enter_refused(call, COSTS_ENTRY_EVENT_UNWANTED);
        return false;
    }
    call->said.line = call->line;
    if (call->work.back) return place_taken_back(call);
    if (per_event && !choose_event(call)) return false;
    if (call->moved && !place_moved(call)) return false;
    note_holder(call);
    return true;
}
