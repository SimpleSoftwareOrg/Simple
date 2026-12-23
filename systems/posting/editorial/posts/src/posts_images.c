#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posts/src/posts_internal.h"

_Static_assert(sizeof(calendar_image_row) == sizeof(posting_pictures_image), "the calendar's rows are pictures");
_Static_assert(CALENDAR_IMAGES_MAX == POSTING_PICTURES_PER_EVENT, "a row holds every picture of a calendar event");
_Static_assert(sizeof(calendar_event_images_set) == offsetof(posting_pictures_change, images), "both lists have one head");

static bool posts_apply_event_images(posts_state *state, const ev_head *head, const calendar_event_images_set *event,
                                     ev_bytes tail) {
    uint32_t need = (uint32_t)event->count * CALENDAR_IMAGE_ROW_BYTES;
    posting_event_fact fact = posts_event_fact(head, event->event_id, POSTING_EVENT_IMAGES);
    posting_pictures_change change = posting_pictures_change_of(event, tail.bytes, tail.len);
    posts_event_images *row;
    if (!posting_pictures_event_list_valid(&change)) return false;
    if (!posting_event_times_take(&state->times, &fact)) return true;
    row = posts_row_for_event(state, &fact);
    if (row == NULL) return posts_is_old_news(state, &fact);
    if (state->next_image_order < UINT64_MAX) state->next_image_order += 1u;
    row->order = state->next_image_order;
    row->count = event->count;
    memset(row->images, 0, sizeof row->images);
    if (need > 0) memcpy(row->images, tail.bytes, need);
    posts_refresh_event_hashes(state, event->event_id);
    return true;
}

void posts_posts_on_event_images(posts_state *state, const ev_head *head,
                                 const calendar_event_images_set *event, ev_bytes tail) {
    if (state == NULL || head == NULL || event == NULL) return;
    if (!posts_apply_event_images(state, head, event, tail) && state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

bool posts_fold_event_images(posts_state *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_images_set event;
    uint32_t fixed = sizeof event;
    ev_bytes tail;
    if (head->len < fixed) return false;
    memcpy(&event, payload, sizeof event);
    tail = (ev_bytes){.bytes = payload + fixed, .len = head->len - fixed};
    return posts_apply_event_images(state, head, &event, tail);
}
