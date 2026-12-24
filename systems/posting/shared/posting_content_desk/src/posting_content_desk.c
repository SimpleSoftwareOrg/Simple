#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"
#include "systems/posting/shared/posting_content_desk/posting_content_desk.h"

static core_str_t pc_bounded_str(const char *ptr, uint16_t len, uint16_t max_len) {
    if (ptr == NULL || len == 0u || len > max_len) return (core_str_t){NULL, 0u};
    return (core_str_t){ptr, len};
}

static const posting_content_post *pc_find_pub_post(const posting_content_state *state,
                                                    const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t pub_slot = pc_find_pub(state, pub_id);
    uint32_t post_slot;
    const posting_content_post *post;
    if (pub_slot == PC_NO_SLOT) return NULL;
    post_slot = pc_find_post(state, state->pubs[pub_slot].post_id);
    if (post_slot == PC_NO_SLOT) return NULL;
    post = &state->posts[post_slot];
    if (post->revision != state->pubs[pub_slot].revision || post->text_bytes > EDITORIAL_TEXT_MAX) return NULL;
    return post;
}

static void pc_fill_desk_content(const posting_content_event *event, uint8_t use_bg,
                                 posting_content_desk_data *dest) {
    if (event->has_content == 0u) return;
    dest->lineup = pc_bounded_str(event->djs, event->djs_bytes, CALENDAR_DJS_MAX);
    if (use_bg != 0u) {
        dest->short_text = pc_bounded_str(event->short_description_bg, event->short_description_bg_bytes,
                                          CALENDAR_SHORT_DESCRIPTION_BG_MAX);
        dest->dress_code = pc_bounded_str(event->dress_code_bg, event->dress_code_bg_bytes,
                                          CALENDAR_DRESS_CODE_BG_MAX);
        return;
    }
    dest->short_text = pc_bounded_str(event->short_description_en, event->short_description_en_bytes,
                                      CALENDAR_SHORT_DESCRIPTION_EN_MAX);
    dest->dress_code = pc_bounded_str(event->dress_code, event->dress_code_bytes, CALENDAR_DRESS_CODE_MAX);
}

static void pc_fill_desk_times(const posting_content_state *state, const posting_content_event *event,
                               posting_content_desk_data *dest) {
    posting_zone_setting zone = pc_zone_setting(state->has_zone != 0u ? &state->zone : NULL);
    if (event->has_core == 0u) return;
    if (!posting_zone_local_date(&zone, event->start_utc, &dest->start_local)) return;
    dest->has_start_local = 1u;
    if (event->end_utc > event->start_utc && posting_zone_local_date(&zone, event->end_utc, &dest->end_local)) {
        dest->has_end_local = 1u;
    }
}

static void pc_fill_desk_event(const posting_content_state *state, const posting_content_event *event,
                               posting_content_desk_data *dest) {
    if (event == NULL) return;
    if (event->has_name != 0u) dest->title = pc_bounded_str(event->name, event->name_len, CALENDAR_TEXT_MAX);
    pc_fill_desk_content(event, dest->use_bg, dest);
    pc_fill_desk_times(state, event, dest);
    if (event->has_tickets != 0u && event->tickets_count > 0u && event->tickets_count <= CALENDAR_TICKETS_MAX) {
        dest->tickets = event->tickets;
        dest->ticket_count = event->tickets_count;
    }
}

bool posting_content_desk_facts(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                posting_content_desk_data *dest) {
    const posting_content_post *post;
    uint32_t event_slot;
    if (state == NULL || pub_id == NULL || dest == NULL) return false;
    memset(dest, 0, sizeof *dest);
    post = pc_find_pub_post(state, pub_id);
    if (post == NULL) return false;
    dest->post_text = pc_bounded_str(post->text, post->text_bytes, EDITORIAL_TEXT_MAX);
    dest->use_bg = (post->lang[0] == 'b' && post->lang[1] == 'g') ? 1u : 0u;
    event_slot = pc_find_event(state, post->event_id);
    if (event_slot != PC_NO_SLOT) pc_fill_desk_event(state, &state->events[event_slot], dest);
    return true;
}

bool posting_content_desk_event_facts(const posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES], uint8_t use_bg,
                                      posting_content_desk_data *dest) {
    if (state == NULL || event_id == NULL || dest == NULL) return false;
    memset(dest, 0, sizeof *dest);
    dest->use_bg = use_bg;
    const uint32_t slot = pc_find_event(state, event_id);
    if (slot == PC_NO_SLOT) return false;
    pc_fill_desk_event(state, &state->events[slot], dest);
    return true;
}
