#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcontract/evsource.h"
#include "systems/posting/shared/post_nights/post_nights_fold.h"
#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"
#include "systems/posting/shared/posting_event_texts/posting_event_texts.h"

enum {
    PC_TEXT_BYTES = 2 * CALENDAR_TEXT_MAX + CALENDAR_DJS_MAX + CALENDAR_DESCRIPTION_EN_MAX + CALENDAR_DESCRIPTION_BG_MAX +
                    CALENDAR_SHORT_DESCRIPTION_EN_MAX + CALENDAR_SHORT_DESCRIPTION_BG_MAX + CALENDAR_DRESS_CODE_MAX + CALENDAR_DRESS_CODE_BG_MAX,
    PC_EVENT_BYTES = offsetof(posting_content_event, name) + PC_TEXT_BYTES + CALENDAR_TICKETS_MAX * CALENDAR_TICKET_ROW_BYTES +
                     CALENDAR_IMAGES_MAX * CALENDAR_IMAGE_ROW_BYTES
};

static post_week_change pc_week_change(posting_content_state *state, uint32_t slot) {
    return (post_week_change){.posts = state->posts, .before = post_week_look(&state->events[slot]),
                              .now_utc = posting_event_times_now(&state->times), .slot = slot};
}

static post_week_change pc_week_before(posting_content_state *state, const posting_content_event *event) {
    return pc_week_change(state, posting_event_book_find(state->events, event->event_id));
}

static posting_event_fact pc_told(const ev_head *head, posting_event_fact fact) {
    fact.source_seq = ev_source_seq(head);
    fact.time_us = head->time_us;
    return fact;
}

static posting_content_event *pc_seat_event(posting_content_state *state, posting_event_fact fact) {
    posting_event_book_seats seats = {.events = state->events, .times = &state->times, .posts = state->posts, .dropped = &state->events_dropped};
    uint8_t before[CALENDAR_ID_BYTES];
    post_week_change change;
    const uint32_t slot = posting_event_book_place(&seats, &fact);
    if (slot == PC_NO_SLOT) return NULL;
    memcpy(before, state->events[slot].event_id, sizeof before);
    change = pc_week_change(state, slot);
    if (memcmp(before, fact.event_id, sizeof before) != 0) post_week_gone(&change);
    posting_event_book_open(&state->events[slot], fact.event_id, pc_take_order(state));
    if (memcmp(before, fact.event_id, sizeof before) != 0) {
        pc_keep_hashes_of_event(state, before);
    }
    return &state->events[slot];
}

static posting_content_event *reset_or_get_event(posting_content_state *state, const ev_head *head, posting_event_fact fact) {
    fact = pc_told(head, fact);
    return posting_event_times_take(&state->times, &fact) ? pc_seat_event(state, fact) : NULL;
}

static post_week_night pc_night(posting_content_state *state, const ev_head *head, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    posting_event_times_see(&state->times, head->time_us);
    return (post_week_night){.posts = state->posts, .names = &state->names, .event_id = event_id, .now_utc = posting_event_times_now(&state->times),
                             .was_over = post_week_was_over(&state->times, event_id) ? 1u : 0u};
}

static void pc_night_told(posting_content_state *state, post_week_night night, const calendar_event_set *event) {
    const uint32_t slot = pc_find_event(state, event->event_id);
    const post_week_seen after = post_week_told(event->start_utc, event->end_utc, event->status);
    post_week_seen before;
    if (slot != PC_NO_SLOT && state->events[slot].has_core != 0) {
        before = post_week_look(&state->events[slot]);
        night.before = &before;
    }
    night.after = &after;
    post_week_note_night(&night);
    post_nights_note_end(&state->names, &state->times, event->event_id);
}

static void take_core(posting_content_event *dest, const calendar_event_set *event) {
    dest->start_utc = event->start_utc;
    dest->end_utc = event->end_utc;
    dest->status = event->status;
    dest->brand = event->brand;
    dest->extra_brands = event->extra_brands;
    dest->kind = event->kind;
    dest->has_core = 1;
}

void posting_content_book_on_eset(void *raw, const ev_head *head, const calendar_event_set *event) {
    posting_content_state *state = raw;
    const posting_event_fact fact = pc_told(head, (posting_event_fact){.event_id = event->event_id, .end_utc = event->end_utc, .kind = POSTING_EVENT_CORE});
    posting_content_event *dest;
    post_week_change change;
    post_week_night night;
    if (pc_all_zero(event->event_id, CALENDAR_ID_BYTES) || event->end_utc <= event->start_utc ||
        !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    night = pc_night(state, head, event->event_id);
    if (!posting_event_times_take(&state->times, &fact)) return;
    pc_night_told(state, night, event);
    dest = pc_seat_event(state, fact);
    if (dest == NULL) return;
    change = pc_week_before(state, dest);
    take_core(dest, event);
    post_week_changed(&change, dest);
    pc_note_changes(state, head->time_us);
    pc_keep_hashes_of_event(state, event->event_id);
}

static bool pc_short_text_valid(const calendar_put_name *event, ev_bytes tail) {
    if (pc_all_zero(event->event_id, CALENDAR_ID_BYTES) || event->text_bytes > CALENDAR_TEXT_MAX) return false;
    return event->text_bytes == tail.len && pc_all_zero(event->reserved, sizeof event->reserved);
}

static void pc_store_short_text(char dest[CALENDAR_TEXT_MAX], uint8_t *dest_len, const calendar_put_name *event,
                                ev_bytes tail) {
    memset(dest, 0, CALENDAR_TEXT_MAX);
    if (event->text_bytes > 0 && tail.bytes != NULL) memcpy(dest, tail.bytes, event->text_bytes);
    memcpy(dest_len, &event->text_bytes, 1);
}

void posting_content_book_on_ename(void *raw, const ev_head *head, const calendar_put_name *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_event *dest;
    post_week_change change;
    if (!pc_short_text_valid(event, tail)) { pc_bump_unapplied(state); return; }
    dest = reset_or_get_event(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_NAME});
    if (dest == NULL) return;
    change = pc_week_before(state, dest);
    pc_store_short_text(dest->name, &dest->name_len, event, tail);
    dest->has_name = 1;
    post_week_changed(&change, dest);
    pc_note_changes(state, head->time_us);
    pc_keep_hashes_of_event(state, event->event_id);
}

void posting_content_book_on_eslug(void *raw, const ev_head *head, const calendar_put_name *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_event *dest;
    _Static_assert(POSTING_CONTENT_SLUG_BYTES == CALENDAR_TEXT_MAX, "a slug is one calendar text");
    if (!pc_short_text_valid(event, tail)) { pc_bump_unapplied(state); return; }
    dest = reset_or_get_event(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_SLUG});
    if (dest == NULL) return;
    pc_store_short_text(dest->slug, &dest->slug_len, event, tail);
    pc_keep_hashes_of_event(state, event->event_id);
}

_Static_assert(sizeof(posting_event_ticket) == sizeof(calendar_ticket_row), "the book keeps the calendar's ticket rows");
_Static_assert(offsetof(posting_event_ticket, name_bg) == offsetof(calendar_ticket_row, name_bg), "with the same names");
_Static_assert(POSTING_EVENT_BOOK_TICKETS == CALENDAR_TICKETS_MAX, "every ticket row has a place");
_Static_assert(sizeof(posting_content_event) == PC_EVENT_BYTES, "every text of the calendar has its room");
_Static_assert(sizeof(calendar_event_content_set) == sizeof(posting_event_texts_head), "the texts keep the calendar's head");
_Static_assert(offsetof(calendar_event_content_set, djs_bytes) == offsetof(posting_event_texts_head, bytes), "seven lengths follow the id");
_Static_assert(offsetof(calendar_event_content_set, cut_fields) == offsetof(posting_event_texts_head, cut_fields), "then the cut texts");
_Static_assert(POSTING_EVENT_TEXTS_CUT_MASK == CALENDAR_CONTENT_CUT_MASK, "one bit for each text");

void posting_content_book_on_ebody(void *raw, const ev_head *head, const calendar_event_content_set *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    posting_event_texts_head texts = posting_event_texts_head_of(event);
    posting_content_event *dest;
    if (!posting_event_book_texts_fit(&state->events[0], &texts, tail.len)) { pc_bump_unapplied(state); return; }
    dest = reset_or_get_event(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_CONTENT});
    if (dest == NULL) return;
    posting_event_book_put_texts(dest, &texts, tail.bytes);
    dest->has_content = 1;
}

static bool tickets_valid(const calendar_event_tickets_set *event, ev_bytes tail) {
    uint32_t need = (uint32_t)event->count * CALENDAR_TICKET_ROW_BYTES;
    if (pc_all_zero(event->event_id, CALENDAR_ID_BYTES) || event->count > CALENDAR_TICKETS_MAX) return false;
    if (event->cut > 1 || need != tail.len) return false;
    return pc_all_zero(event->reserved, sizeof event->reserved);
}

void posting_content_book_on_etix(void *raw, const ev_head *head, const calendar_event_tickets_set *event,
                                  ev_bytes tail) {
    posting_event_book_rows tickets = {.rows = tail.bytes, .count = event->count, .cut = event->cut};
    posting_content_state *state = raw;
    posting_content_event *dest;
    if (!tickets_valid(event, tail)) { pc_bump_unapplied(state); return; }
    dest = reset_or_get_event(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_TICKETS});
    if (dest != NULL) posting_event_book_put_tickets(dest, &tickets);
}

void posting_content_book_on_eimg(void *raw, const ev_head *head, const calendar_event_images_set *event,
                                  ev_bytes tail) {
    posting_pictures_change change = posting_pictures_change_of(event, tail.bytes, tail.len);
    posting_event_book_rows images = {.rows = tail.bytes, .count = event->count, .cut = event->cut};
    posting_content_state *state = raw;
    posting_content_event *dest;
    if (!posting_pictures_event_list_valid(&change)) { pc_bump_unapplied(state); return; }
    dest = reset_or_get_event(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_IMAGES});
    if (dest == NULL) return;
    posting_event_book_put_images(dest, &images);
    pc_note_pictures(state, event->event_id, head->time_us);
    pc_keep_hashes_of_event(state, event->event_id);
}

void posting_content_book_on_edrop(void *raw, const ev_head *head, const calendar_drop_event *event) {
    posting_content_state *state = raw;
    const posting_event_fact fact = pc_told(head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_REMOVED});
    const post_week_night night = pc_night(state, head, event->event_id);
    uint32_t slot = pc_find_event(state, event->event_id);
    post_week_change change;
    if (!posting_event_times_take(&state->times, &fact)) return;
    if (!posting_event_times_holds(&state->times, event->event_id, POSTING_EVENT_CORE)) post_week_note_night(&night);
    if (slot == PC_NO_SLOT) return;
    change = pc_week_change(state, slot);
    posting_event_book_forget(&state->events[slot], &state->times);
    if (state->events[slot].has_core == 0) post_week_gone(&change);
    else post_week_changed(&change, &state->events[slot]);
    pc_keep_hashes_of_event(state, event->event_id);
}

void posting_content_book_on_tick(void *raw, const ev_head *head, const clock_tick *event) {
    posting_content_state *state = raw;
    if (event != NULL) posting_event_times_tick(&state->times, head->time_us);
}
