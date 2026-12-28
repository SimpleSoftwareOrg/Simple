#include "systems/posting/editorial/posting_out/posting_out.h"

static bool sends_by_itself(const posting_content_state *state, uint8_t channel) {
    posting_content_channel found;
    return posting_content_channel_of(state, channel, &found) && found.has_desc != 0 && found.desc.mode == EDITORIAL_MODE_API;
}

static bool needs_a_place(const posting_content_approval *found) {
    if (found->route.has_place != 0 || found->route_why != POSTING_APPROVAL_OK) return false;
    return found->is_live == 0 && found->older_live == 0 && found->edits_live == 0 && found->without_number == 0;
}

static const posting_content_post *placeless_in_any_mode(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                         posting_content_approval *found) {
    const uint32_t slot = state == NULL || post_id == NULL ? POSTING_CONTENT_POSTS_CAP : posting_book_find_post(state->posts, post_id);
    if (slot >= POSTING_CONTENT_POSTS_CAP) return NULL;
    return posting_content_approval_of(state, post_id, found) && needs_a_place(found) ? &state->posts[slot] : NULL;
}

static const posting_content_post *placeless(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                             posting_content_approval *found) {
    const posting_content_post *post = placeless_in_any_mode(state, post_id, found);
    return post != NULL && sends_by_itself(state, post->channel) ? post : NULL;
}

static bool is_to_go(const posting_content_post *post, const posting_content_approval *found) {
    if (post == NULL || found->send_why != POSTING_APPROVAL_OK) return false;
    return post->state == EDITORIAL_POST_APPROVED_STATE || post->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static uint16_t route_of(const posting_content_state *state, const posting_content_post *post) {
    const posting_route_subject subject = posting_event_book_subject(state->events, post);
    return posting_route_ids_for(&state->places, &subject)->route_id;
}

bool posting_content_has_no_place(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint16_t *route_id) {
    posting_content_approval found;
    const posting_content_post *post = placeless(state, post_id, &found);
    if (post == NULL) return false;
    *route_id = route_of(state, post);
    return true;
}

bool posting_content_waits_for_its_place(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    return placeless(state, post_id, &found) != NULL && found.approve_again != 0 && found.place_moved != 0;
}

bool posting_content_goes_nowhere(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    return is_to_go(placeless(state, post_id, &found), &found);
}

bool posting_content_would_go_nowhere(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    return is_to_go(placeless_in_any_mode(state, post_id, &found), &found);
}

static bool address_takes_the_yes(const posting_content_state *state, uint8_t channel, const posting_out_first *first) {
    return first->has_address != 0 && state->channels[channel - 1u].desc.service == POSTING_CONTENT_SERVICE_WITH_EVENT;
}

static bool route_is_asked(const posting_content_state *state, const posting_content_post *post, const posting_out_first *first) {
    const posting_route_subject subject = posting_event_book_subject(state->events, post);
    const uint16_t now = posting_route_ids_for(&state->places, &subject)->route_id;
    if (first->route_id == 0) return now == 0 && post->channel == first->channel;
    if (first->route_id > POSTING_ROUTE_ROUTES || (now != 0 && now < first->route_id)) return false;
    return posting_route_matches(&state->places.routes[first->route_id - 1u], &subject);
}

bool posting_out_gets_its_place(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], const posting_out_first *first) {
    posting_content_approval found;
    const posting_content_post *post = placeless(state, post_id, &found);
    if (first->has_place == 0 || !is_to_go(post, &found) || address_takes_the_yes(state, post->channel, first)) return false;
    return route_is_asked(state, post, first);
}

bool posting_content_change_has_no_place(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint16_t *route_id) {
    posting_content_approval found;
    if (!posting_content_approval_of(state, post_id, &found) || found.older_live == 0 || found.route.has_place != 0) return false;
    *route_id = route_of(state, &state->posts[posting_book_find_post(state->posts, post_id)]);
    return true;
}
