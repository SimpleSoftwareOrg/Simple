#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/trade/mix/mix_scheme/src/mix_scheme_part.h"
#include "systems/trade/shared/trade_text/trade_text.h"

_Static_assert(CALENDAR_ID_BYTES == MIX_SERIES_BYTES, "one calendar id size");
_Static_assert(CALENDAR_TEXT_MAX == MIX_SCHEME_NAME_BYTES, "an event name fits whole");

static void count_dropped(mix_scheme_book *book) {
    if (book->dropped < UINT32_MAX) book->dropped++;
}

static mix_scheme_event *claim(mix_scheme_book *book, const uint8_t identity[MIX_SERIES_BYTES]) {
    mix_scheme_event *event = NULL;
    for (uint32_t index = 0; index < book->event_count && index < MIX_SCHEME_EVENTS; index++) {
        if (memcmp(book->events[index].identity, identity, MIX_SERIES_BYTES) == 0) return &book->events[index];
    }
    if (book->event_count >= MIX_SCHEME_EVENTS) {
        count_dropped(book);
        return NULL;
    }
    event = &book->events[book->event_count];
    book->event_count++;
    *event = (mix_scheme_event){.set_us = INT64_MIN, .series_us = INT64_MIN, .name_us = INT64_MIN};
    memcpy(event->identity, identity, MIX_SERIES_BYTES);
    return event;
}

void mix_scheme_book_on_event_set(mix_scheme_book *book, const ev_head *head, const calendar_event_set *event) {
    mix_scheme_event *kept = claim(book, event->event_id);
    if (kept == NULL || head->time_us < kept->set_us) return;
    kept->set_us = head->time_us;
    kept->night = eutime_night(event->start_utc, MIX_SCHEME_UTC_OFFSET_S);
    kept->status = event->status;
    kept->removed = 0;
}

void mix_scheme_book_on_removed(mix_scheme_book *book, const ev_head *head, const calendar_drop_event *event) {
    mix_scheme_event *kept = claim(book, event->event_id);
    if (kept == NULL || head->time_us < kept->set_us) return;
    kept->set_us = head->time_us;
    kept->removed = 1;
}

void mix_scheme_book_on_series(mix_scheme_book *book, const ev_head *head, const calendar_put_event_series *event) {
    mix_scheme_event *kept = claim(book, event->event_id);
    if (kept == NULL || head->time_us < kept->series_us) return;
    kept->series_us = head->time_us;
    memcpy(kept->series, event->series_id, MIX_SERIES_BYTES);
}

void mix_scheme_book_on_named(mix_scheme_book *book, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    mix_scheme_event *kept = claim(book, event->event_id);
    if (kept == NULL || head->time_us < kept->name_us || tail.len > sizeof kept->name) return;
    kept->name_us = head->time_us;
    memset(kept->name, 0, sizeof kept->name);
    if (tail.len > 0u) memcpy(kept->name, tail.bytes, tail.len);
}

static bool same_key(const mix_scheme_set *one, const mix_scheme_set *other) {
    return one->night == other->night && one->from_night == other->from_night &&
           memcmp(one->series, other->series, MIX_SERIES_BYTES) == 0;
}

static mix_scheme_entry *slot_of(mix_scheme_book *book, const mix_scheme_set *key) {
    for (uint32_t index = 0; index < book->scheme_count && index < MIX_SCHEME_SCHEMES; index++) {
        if (same_key(&book->schemes[index].key, key)) return &book->schemes[index];
    }
    if (book->scheme_count >= MIX_SCHEME_SCHEMES) return NULL;
    book->scheme_count++;
    return &book->schemes[book->scheme_count - 1u];
}

bool mix_scheme_has_room(const mix_scheme_book *book, const mix_scheme_set *key) {
    if (book->scheme_count < MIX_SCHEME_SCHEMES) return true;
    for (uint32_t index = 0; index < MIX_SCHEME_SCHEMES; index++) {
        if (same_key(&book->schemes[index].key, key)) return true;
    }
    return false;
}

static void keep_row(mix_scheme_row *kept, const unsigned char *bytes) {
    mix_scheme_row given;
    memcpy(&given, bytes, sizeof given);
    *kept = given;
    trade_text_keep(kept->who, given.who, sizeof kept->who);
}

void mix_scheme_book_on_scheme_set(mix_scheme_book *book, const ev_head *head, const mix_scheme_set *event, ev_bytes tail) {
    mix_scheme_entry *slot = NULL;
    (void)head;
    if (event->count > MIX_SCHEME_ROWS_MAX || tail.len != event->count * sizeof(mix_scheme_row)) return;
    slot = slot_of(book, event);
    if (slot == NULL) {
        count_dropped(book);
        return;
    }
    memset(slot, 0, sizeof *slot);
    slot->key = *event;
    for (uint32_t row = 0; row < event->count; row++) keep_row(&slot->rows[row], tail.bytes + row * sizeof(mix_scheme_row));
}
