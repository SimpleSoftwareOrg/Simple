#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

static void fill_route_entry(posting_route_row *slot, const editorial_route_set *event) {
    memset(slot, 0, sizeof *slot);
    slot->lead_s = event->lead_s;
    slot->route_id = event->route_id;
    slot->channel = event->channel;
    slot->brand = event->brand;
    slot->kind_mask = event->kind_mask;
    slot->enabled = event->enabled;
    memcpy(slot->lang, event->lang, EDITORIAL_LANG_BYTES);
    slot->flags = event->flags;
    slot->used = 1;
}

void posting_content_book_on_rset(void *raw, const ev_head *head, const editorial_route_set *event) {
    posting_content_state *state = raw;
    posting_event_times_see(&state->times, head->time_us);
    if (event->route_id < 1 || event->route_id > EDITORIAL_ROUTES_MAX ||
        event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX ||
        event->enabled > 1 || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    fill_route_entry(&state->places.routes[event->route_id - 1u], event);
}

static bool read_route_ids(const editorial_route_ids_set *event, ev_bytes tail, posting_content_route_ids *dest) {
    posting_route_ids_input input = {.bytes = tail.bytes, .len = tail.len, .count = event->id_count,
                                     .lens = {event->len_0, event->len_1, event->len_2, event->len_3}};
    memcpy(input.kinds, event->kinds, sizeof input.kinds);
    if (!posting_route_read_ids(&input, dest)) return false;
    dest->channel = event->channel;
    dest->route_id = event->route_id;
    return true;
}

void posting_content_book_on_rids(void *raw, const ev_head *head, const editorial_route_ids_set *event,
                                  ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_route_ids parsed;
    (void)head;
    if (event->route_id > EDITORIAL_ROUTES_MAX || event->channel < 1 ||
        event->channel > EDITORIAL_CHANNELS_MAX || event->id_count > EDITORIAL_ROUTE_IDS_MAX ||
        !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    if (!read_route_ids(event, tail, &parsed)) { pc_bump_unapplied(state); return; }
    if (event->route_id == 0) state->places.channel_route_ids[event->channel - 1u] = parsed;
    else state->places.route_slot_ids[event->route_id - 1u] = parsed;
}

void posting_content_book_on_rstory(void *raw, const ev_head *head, const editorial_route_story_set *event) {
    posting_content_state *state = raw; uint8_t value; (void)head;
    if (event == NULL || event->route_id > EDITORIAL_ROUTES_MAX || event->channel < 1 ||
        event->channel > EDITORIAL_CHANNELS_MAX || event->story > 1 ||
        !pc_all_zero(event->reserved, sizeof event->reserved)) { pc_bump_unapplied(state); return; }
    value = event->story != 0 ? 2u : 1u;
    if (event->route_id == 0) state->places.channel_story[event->channel - 1u] = value; else state->places.route_story[event->route_id - 1u] = value;
}
