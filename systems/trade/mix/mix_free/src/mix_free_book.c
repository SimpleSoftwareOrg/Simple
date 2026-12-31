#include <string.h>

#include "systems/trade/mix/mix_free/src/mix_free_part.h"
#include "systems/trade/shared/trade_text/trade_text.h"

const mix_free_night *mix_free_night_of(const mix_free_book *book, int32_t night) {
    if (book == NULL) return NULL;
    for (uint32_t index = 0; index < book->count && index < MIX_FREE_NIGHTS; index++) {
        if (book->nights[index].night == night) return &book->nights[index];
    }
    return NULL;
}

uint16_t mix_free_people_on(const mix_free_book *book, int32_t night) {
    const mix_free_night *found = mix_free_night_of(book, night);
    return found == NULL ? 0u : found->people;
}

bool mix_free_has_room(const mix_free_book *book, int32_t night) {
    if (book == NULL) return false;
    if (book->count < MIX_FREE_NIGHTS) return true;
    return mix_free_night_of(book, night) != NULL;
}

static bool event_valid(const mix_free_set *event, ev_bytes tail) {
    if (event->night < MIX_NIGHT_MIN || event->night > MIX_NIGHT_MAX) return false;
    if (event->people > MIX_FREE_PEOPLE_MAX || event->reason_bytes > MIX_FREE_REASON_MAX) return false;
    if (tail.len > 0u && tail.bytes == NULL) return false;
    return event->reserved == 0u && tail.len == event->reason_bytes;
}

static mix_free_night *claim(mix_free_book *book, int32_t night) {
    mix_free_night *slot = NULL;
    for (uint32_t index = 0; index < book->count && index < MIX_FREE_NIGHTS; index++) {
        if (book->nights[index].night == night) return &book->nights[index];
    }
    if (book->count >= MIX_FREE_NIGHTS) {
        if (book->dropped < UINT32_MAX) book->dropped++;
        return NULL;
    }
    slot = &book->nights[book->count];
    book->count++;
    *slot = (mix_free_night){.set_us = INT64_MIN, .night = night};
    return slot;
}

void mix_free_book_on_free_set(mix_free_book *book, const ev_head *head, const mix_free_set *event, ev_bytes tail) {
    mix_free_night *kept = NULL;
    char given[MIX_FREE_REASON_ROOM] = {0};
    if (book == NULL || head == NULL || event == NULL || !event_valid(event, tail)) return;
    kept = claim(book, event->night);
    if (kept == NULL || head->time_us < kept->set_us) return;
    kept->set_us = head->time_us;
    kept->people = event->people;
    if (tail.len > 0u) memcpy(given, tail.bytes, tail.len);
    trade_text_keep(kept->reason, given, sizeof kept->reason);
    if (book->sets < UINT32_MAX) book->sets++;
}
