#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

_Static_assert(POSTING_ROUTE_ROUTES == EDITORIAL_ROUTES_MAX, "the table holds every route");
_Static_assert(POSTING_ROUTE_CHANNELS == EDITORIAL_CHANNELS_MAX, "the table holds every channel");
_Static_assert(POSTING_ROUTE_KINDS == EDITORIAL_KIND_MAX + 1, "a route names every kind of event");
_Static_assert(POSTING_ROUTE_NEEDS_NAME == EDITORIAL_ROUTE_REQUIRE_NAMED, "the flag that asks for a name");
_Static_assert(POSTING_ROUTE_EXTRA_BRANDS == EDITORIAL_ROUTE_EXTRA_BRANDS, "the flag that looks at extra brands");
_Static_assert(POSTING_ROUTE_IDS == EDITORIAL_ROUTE_IDS_MAX, "a route holds every id of its fact");
_Static_assert(POSTING_ROUTE_ID_BYTES == EDITORIAL_ROUTE_ID_BYTES_MAX, "an id fits as it is");
_Static_assert((int)POSTING_ROUTE_ACCOUNT_TEST == (int)EDITORIAL_ACCOUNT_TEST && (int)POSTING_ROUTE_ACCOUNT_LIVE == (int)EDITORIAL_ACCOUNT_LIVE,
               "an account is kept as it was written");
_Static_assert(POSTING_ROUTE_ID_KINDS == EDITORIAL_ROUTE_ID_KIND_MAX, "every kind of id is known");

_Static_assert(sizeof(posting_route_form) == sizeof(editorial_route_form_set), "a form is kept as it was written");
_Static_assert(offsetof(posting_route_form, variants) == offsetof(editorial_route_form_set, variants), "both forms have one head");
_Static_assert(POSTING_ROUTE_PREFIX_BYTES == EDITORIAL_IMAGE_PREFIX_MAX, "every valid prefix fits");

void pc_note_changes(posting_content_state *state, int64_t time_us) {
    const posting_send_facts facts = pc_facts_of(state, 0);
    posting_send_note_changes(&facts, state->posts, time_us);
}

static void pc_note_moves(const posting_content_state *state, const posting_content_post *post, const posting_content_pub *pub,
                          posting_content_view *dest) {
    const posting_content_pub *message = posting_book_message_of(state->pubs, pub);
    const posting_send_facts facts = pc_facts_of(state, post->channel);
    posting_content_approval found;
    memset(&found, 0, sizeof found);
    posting_send_judge_route(&facts, post, &found);
    dest->place_moved = found.place_moved;
    dest->message_moved = message == NULL || !posting_send_stands_here(&facts, post, message) ? 1u : 0u;
}

void pc_fill_place(const posting_content_state *state, const posting_content_pub *pub, posting_content_view *dest) {
    const posting_content_route_ids *ids = posting_route_channel_ids(&state->places, pub->channel);
    uint32_t slot = pc_find_post(state, pub->post_id);
    posting_route_subject subject;
    dest->story = posting_route_story_of(&state->places, 0, pub->channel);
    dest->account = posting_route_account_of(&state->places, pub->channel);
    dest->message_moved = 1;
    if (slot != PC_NO_SLOT && state->posts[slot].channel == pub->channel) {
        subject = posting_event_book_subject(state->events, &state->posts[slot]);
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
    subject = posting_event_book_subject(state->events, &state->posts[slot]);
    if (subject.channel != channel) return posting_route_story_of(&state->places, 0, channel);
    return posting_route_story_for(&state->places, &subject);
}

bool posting_content_post_form_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                  posting_route_form *dest) {
    uint32_t slot = pc_find_post(state, post_id);
    memset(dest, 0, sizeof *dest);
    if (slot == PC_NO_SLOT) return false;
    const posting_send_facts facts = pc_facts_of(state, state->posts[slot].channel);
    return posting_send_form_of(&facts, &state->posts[slot], dest);
}

uint8_t posting_content_route_story_of(const posting_content_state *state, uint16_t route_id, uint8_t channel) {
    return state == NULL ? 0u : posting_route_story_of(&state->places, route_id, channel);
}

core_str_t posting_content_find_route_id(const posting_content_view *item, uint8_t kind) {
    return item == NULL ? (core_str_t){NULL, 0} : posting_route_id_of(&item->route_ids, kind);
}
