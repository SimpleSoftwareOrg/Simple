#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

_Static_assert(POSTING_ROUTE_ROUTES == EDITORIAL_ROUTES_MAX, "the table holds every route");
_Static_assert(POSTING_ROUTE_CHANNELS == EDITORIAL_CHANNELS_MAX, "the table holds every channel");
_Static_assert(POSTING_ROUTE_KINDS == EDITORIAL_KIND_MAX + 1, "a route names every kind of event");
_Static_assert(POSTING_ROUTE_NEEDS_NAME == EDITORIAL_ROUTE_REQUIRE_NAMED, "the flag that asks for a name");
_Static_assert(POSTING_ROUTE_EXTRA_BRANDS == EDITORIAL_ROUTE_EXTRA_BRANDS, "the flag that looks at extra brands");
_Static_assert(POSTING_ROUTE_IDS == EDITORIAL_ROUTE_IDS_MAX, "a route holds every id of its fact");
_Static_assert(POSTING_ROUTE_ID_BYTES == EDITORIAL_ROUTE_ID_BYTES_MAX, "an id fits as it is");
_Static_assert(POSTING_ROUTE_ID_KINDS == EDITORIAL_ROUTE_ID_KIND_MAX, "every kind of id is known");

_Static_assert(sizeof(posting_route_form) == sizeof(editorial_route_form_set), "a form is kept as it was written");
_Static_assert(offsetof(posting_route_form, variants) == offsetof(editorial_route_form_set, variants), "both forms have one head");
_Static_assert(POSTING_ROUTE_PREFIX_BYTES == EDITORIAL_IMAGE_PREFIX_MAX, "every valid prefix fits");

static posting_route_subject pc_subject_of(const posting_content_state *state, const posting_content_post *post) {
    uint32_t slot = pc_find_event(state, post->event_id);
    posting_route_subject subject = {.channel = post->channel, .brand = post->brand, .kind = post->kind, .is_named = 1,
                                     .lang = {post->lang[0], post->lang[1]}};
    if (!posting_approval_has_no_event(post->event_id)) subject.needs_route = 1;
    if (slot == PC_NO_SLOT || state->events[slot].has_core == 0) return subject;
    subject.brand = state->events[slot].brand;
    subject.extra_brands = state->events[slot].extra_brands;
    subject.kind = state->events[slot].kind;
    if (state->events[slot].has_name == 0 || state->events[slot].name_len == 0) subject.is_named = 0;
    return subject;
}

const posting_content_route_ids *pc_route_ids_for(const posting_content_state *state, const posting_content_post *post) {
    posting_route_subject subject = pc_subject_of(state, post);
    return posting_route_ids_for(&state->places, &subject);
}

posting_route_counts pc_counts_of(const posting_content_state *state, uint8_t channel) {
    posting_route_counts counts = state->changes;
    counts.prefix = posting_route_prefix_changes(&state->places, channel);
    return counts;
}

static posting_route_pictures pc_pictures_kind(const posting_content_post *post) {
    if (post->image_count == 0) return POSTING_ROUTE_PICTURES_NONE;
    return posting_approval_has_no_event(post->event_id) ? POSTING_ROUTE_PICTURES_OWN : POSTING_ROUTE_PICTURES_CALENDAR;
}

void pc_judge_route(const posting_content_state *state, const posting_content_post *post, posting_content_approval *dest) {
    posting_route_counts counts = pc_counts_of(state, post->channel);
    dest->subject = pc_subject_of(state, post);
    dest->approved_story = post->setup.route.is_story;
    dest->place_changed_us = post->setup.place_changed_us;
    dest->marks = posting_route_marks(&post->setup, &counts, pc_pictures_kind(post));
    if (!posting_route_apply(&state->places, &dest->subject, &dest->route)) dest->route_why = POSTING_APPROVAL_NO_ROUTE;
    if (dest->route.other_brands != 0) dest->route_why = POSTING_APPROVAL_OTHER_BRANDS;
    if (dest->subject.needs_route != 0 && dest->route.has_route == 0) dest->route_why = POSTING_APPROVAL_NO_ROUTE;
    dest->place_moved = memcmp(post->setup.route.place, dest->route.place, POSTING_ROUTE_PLACE_BYTES) != 0 ? 1u : 0u;
    if ((dest->marks & POSTING_ROUTE_PLACE_CHANGED) != 0) dest->place_moved = 1;
}

static bool pc_has_its_event(const posting_content_state *state, const posting_content_post *post) {
    uint32_t slot = pc_find_event(state, post->event_id);
    return posting_approval_has_no_event(post->event_id) || (slot != PC_NO_SLOT && state->events[slot].has_core != 0);
}

static bool pc_waits_to_go(const posting_content_post *post) {
    return post->used != 0 && post->has_approval != 0 && post->approval_form == PC_FORM_SEND && post->is_live == 0;
}

void pc_note_changes(posting_content_state *state, int64_t time_us) {
    for (uint32_t index = 0; index < POSTING_CONTENT_POSTS_CAP; index++) {
        posting_content_post *post = &state->posts[index];
        posting_route_subject subject = pc_subject_of(state, post);
        posting_route_applied now;
        if (!pc_waits_to_go(post) || !pc_has_its_event(state, post)) continue;
        if (posting_route_apply(&state->places, &subject, &now)) posting_route_note(&post->setup, &now, time_us);
    }
}

static void pc_note_moves(const posting_content_state *state, const posting_content_post *post, const posting_content_pub *pub,
                          posting_content_view *dest) {
    const posting_content_pub *message = posting_book_message_of(state->pubs, pub);
    posting_content_approval found;
    memset(&found, 0, sizeof found);
    pc_judge_route(state, post, &found);
    dest->place_moved = found.place_moved;
    dest->message_moved = found.place_moved != 0 || message == NULL || !posting_book_place_held(post, message) ? 1u : 0u;
}

void pc_fill_place(const posting_content_state *state, const posting_content_pub *pub, posting_content_view *dest) {
    const posting_content_route_ids *ids = posting_route_channel_ids(&state->places, pub->channel);
    uint32_t slot = pc_find_post(state, pub->post_id);
    posting_route_subject subject;
    dest->story = posting_route_story_of(&state->places, 0, pub->channel);
    dest->message_moved = 1;
    if (slot != PC_NO_SLOT && state->posts[slot].channel == pub->channel) {
        subject = pc_subject_of(state, &state->posts[slot]);
        ids = posting_route_ids_for(&state->places, &subject);
        dest->story = posting_route_story_for(&state->places, &subject);
        pc_note_moves(state, &state->posts[slot], pub, dest);
    }
    if (ids != NULL) dest->route_ids = *ids;
}

uint8_t posting_content_post_story_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                      uint8_t channel) {
    uint32_t slot;
    posting_route_subject subject;
    if (state == NULL || post_id == NULL) return 0u;
    slot = pc_find_post(state, post_id);
    if (slot == PC_NO_SLOT) return 0u;
    subject = pc_subject_of(state, &state->posts[slot]);
    if (subject.channel != channel) return posting_route_story_of(&state->places, 0, channel);
    return posting_route_story_for(&state->places, &subject);
}

bool posting_content_post_form_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                  posting_route_form *dest) {
    uint32_t slot = pc_find_post(state, post_id);
    posting_route_subject subject;
    memset(dest, 0, sizeof *dest);
    if (slot == PC_NO_SLOT) return false;
    subject = pc_subject_of(state, &state->posts[slot]);
    return posting_route_form_for(&state->places, &subject, NULL, dest);
}

uint8_t posting_content_route_story_of(const posting_content_state *state, uint16_t route_id, uint8_t channel) {
    return state == NULL ? 0u : posting_route_story_of(&state->places, route_id, channel);
}

core_str_t posting_content_find_route_id(const posting_content_view *item, uint8_t kind) {
    return item == NULL ? (core_str_t){NULL, 0} : posting_route_id_of(&item->route_ids, kind);
}
