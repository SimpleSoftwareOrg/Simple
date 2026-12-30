#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/hex.h"
#include "systems/money/money/costs_enter/src/costs_enter_part.h"

static const money_venue_event *calendar_of(const costs_enter_call *call, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    return money_venue_event_of(call->work.input->venue, event);
}

void costs_enter_digits(core_buf_t *text, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    char digits[COSTS_ENTER_DIGITS];
    core_hex_write(digits, event, COSTS_ENTER_DIGITS / CORE_HEX_SIGNS_OF_BYTE);
    core_buf_put(text, digits, COSTS_ENTER_DIGITS);
}

bool costs_enter_digits_are(const uint8_t event[MONEY_COSTS_ID_BYTES], core_str_t given) {
    char digits[COSTS_ENTER_DIGITS];
    core_hex_write(digits, event, COSTS_ENTER_DIGITS / CORE_HEX_SIGNS_OF_BYTE);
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

void costs_enter_offer(costs_enter_call *call, uint32_t before, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    if (before < COSTS_ENTER_CHOICES) costs_enter_choice(call, event);
}

void costs_enter_put_left(costs_enter_call *call, uint32_t offered) {
    if (offered <= COSTS_ENTER_CHOICES) return;
    costs_words_text(call->work.text, "\nand ");
    costs_words_number(call->work.text, offered - COSTS_ENTER_CHOICES);
    costs_words_text(call->work.text, " more.");
}

bool costs_enter_next_event(costs_enter_call *call, int32_t night, costs_night_cursor *cursor) {
    return costs_night_next_event(call->work.input->venue, night, cursor, &call->room->met);
}

size_t costs_enter_places(costs_enter_call *call, const costs_place *place) {
    const costs_ask_in *input = call->work.input;
    costs_night_input night_input = {.book = input->book, .venue = input->venue, .sales = input->sales,
                                     .picked = &call->room->picked, .day = place->day};
    costs_night_list list = {.place = call->room->places, .cap = COSTS_ENTER_PLACES};
    if (call->how == MONEY_COSTS_PER_PERSON_EVENT) night_input.only_event = place->event;
    return costs_night_places(&night_input, &call->room->night, call->line, &list);
}

typedef struct entry_search {
    const costs_entry *found;
    uint32_t count;
} entry_search;

static bool gone_event_on(costs_enter_call *call, const money_costs_entry_set *said, int32_t night) {
    costs_place place = {.line = call->line, .day = night, .part = said->part};
    size_t count;
    memcpy(place.event, said->event, sizeof place.event);
    count = costs_enter_places(call, &place);
    for (size_t index = 0; index < count && index < COSTS_ENTER_PLACES; index++) {
        const costs_night_place *found = &call->room->places[index];
        if (found->part == said->part && costs_same_id(found->event, said->event)) return true;
    }
    return false;
}

static bool on_night(costs_enter_call *call, const money_costs_entry_set *said, int32_t night) {
    const money_venue_event *known = calendar_of(call, said->event);
    if (call->how != MONEY_COSTS_PER_PERSON_EVENT) return said->day == night;
    if (known != NULL && known->core.brand != 0) return money_venue_event_night(known) == night;
    return gone_event_on(call, said, night);
}

static bool stands_at(costs_enter_call *call, const money_costs_entry_set *said, int32_t night) {
    if (said->line != call->line || said->part != call->said.part || !fits(call, said->event)) return false;
    return costs_entry_living(call->work.input->book, call->line, said->fact) != NULL && on_night(call, said, night);
}

static entry_search search(costs_enter_call *call, int32_t night) {
    const costs_book *book = call->work.input->book;
    entry_search found = {.count = 0};
    if (call->how == MONEY_COSTS_PER_PERSON_EVENT) costs_night_pick(book, night, &call->room->picked);
    for (uint32_t index = 0; index < book->n_entries && index < COSTS_ENTRIES_CAP; index++) {
        if (!stands_at(call, &book->entry[index].said, night)) continue;
        found.found = &book->entry[index];
        found.count++;
    }
    return found;
}

static void offer_entries(costs_enter_call *call, int32_t night) {
    const costs_book *book = call->work.input->book;
    uint32_t offered = 0;
    ask_which(call);
    for (uint32_t index = 0; index < book->n_entries && index < COSTS_ENTRIES_CAP; index++) {
        if (!stands_at(call, &book->entry[index].said, night)) continue;
        costs_enter_offer(call, offered, book->entry[index].said.event);
        offered++;
    }
    costs_enter_put_left(call, offered);
}

static bool named(costs_enter_call *call, int32_t night, const costs_entry **entry) {
    entry_search found = search(call, night);
    *entry = found.found;
    if (found.count == 1) return true;
    if (found.count == 0) {
        costs_ask_refuse(&call->work, "nothing is entered for this line, night and part. Nothing changed.");
        costs_enter_put_events(call);
        return false;
    }
    offer_entries(call, night);
    return false;
}

static bool refuse_no_event(costs_enter_call *call) {
    costs_ask_refuse(&call->work, "this line is per event, and that night has no such event. Nothing changed.");
    costs_enter_put_events(call);
    return false;
}

static bool refuse_events(costs_enter_call *call) {
    costs_night_cursor cursor = {.step = 0};
    uint32_t offered = 0;
    ask_which(call);
    while (costs_enter_next_event(call, call->night, &cursor)) {
        const uint8_t *event = call->room->met.held.identity;
        if (!fits(call, event)) continue;
        costs_enter_offer(call, offered, event);
        offered++;
    }
    costs_enter_put_left(call, offered);
    return false;
}

typedef struct fitting_events {
    uint8_t live[MONEY_COSTS_ID_BYTES];
    uint8_t cancelled[MONEY_COSTS_ID_BYTES];
    uint32_t n_live;
    uint32_t n_cancelled;
} fitting_events;

static fitting_events events_that_fit(costs_enter_call *call) {
    costs_night_cursor cursor = {.step = 0};
    fitting_events found = {.n_live = 0};
    while (costs_enter_next_event(call, call->night, &cursor)) {
        const costs_night_event *met = &call->room->met;
        if (!fits(call, met->held.identity)) continue;
        memcpy(met->cancelled ? found.cancelled : found.live, met->held.identity, MONEY_COSTS_ID_BYTES);
        if (met->cancelled) found.n_cancelled++;
        else found.n_live++;
    }
    return found;
}

static bool stored_event(costs_enter_call *call) {
    entry_search found = search(call, call->night);
    if (found.count != 1) return refuse_no_event(call);
    memcpy(call->said.event, found.found->said.event, MONEY_COSTS_ID_BYTES);
    return true;
}

static bool choose_event(costs_enter_call *call) {
    fitting_events found = events_that_fit(call);
    uint32_t count = found.n_live != 0 ? found.n_live : found.n_cancelled;
    if (count > 1) return refuse_events(call);
    if (count == 0) return stored_event(call);
    memcpy(call->said.event, found.n_live != 0 ? found.live : found.cancelled, MONEY_COSTS_ID_BYTES);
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
