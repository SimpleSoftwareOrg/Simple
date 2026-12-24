#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

static bool sends_by_itself(const posting_content_state *state, uint8_t channel) {
    if (channel < 1 || channel > POSTING_CONTENT_CHANNELS_CAP || state->channels[channel - 1u].has_desc == 0) return false;
    return state->channels[channel - 1u].desc.mode == EDITORIAL_MODE_API;
}

static bool needs_a_place(const posting_content_approval *found) {
    if (found->route.has_place != 0 || found->route_why != POSTING_APPROVAL_OK) return false;
    return found->is_live == 0 && found->older_live == 0 && found->edits_live == 0 && found->without_number == 0;
}

static const posting_content_post *placeless(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                             posting_content_approval *found) {
    const uint32_t slot = state == NULL || post_id == NULL ? PC_NO_SLOT : pc_find_post(state, post_id);
    if (slot == PC_NO_SLOT || !sends_by_itself(state, state->posts[slot].channel)) return NULL;
    pc_check_approval(state, &state->posts[slot], found);
    return needs_a_place(found) ? &state->posts[slot] : NULL;
}

bool posting_content_has_no_place(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint16_t *route_id) {
    posting_content_approval found;
    const posting_content_post *post = placeless(state, post_id, &found);
    if (post == NULL) return false;
    *route_id = pc_route_ids_for(state, post)->route_id;
    return true;
}

bool posting_content_goes_nowhere(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    const posting_content_post *post = placeless(state, post_id, &found);
    if (post == NULL || found.send_why != POSTING_APPROVAL_OK) return false;
    return post->state == EDITORIAL_POST_APPROVED_STATE || post->state == EDITORIAL_POST_SCHEDULED_STATE;
}

bool posting_content_change_has_no_place(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint16_t *route_id) {
    posting_content_approval found;
    const uint32_t slot = pc_find_post(state, post_id);
    if (slot == PC_NO_SLOT) return false;
    pc_check_approval(state, &state->posts[slot], &found);
    if (found.older_live == 0 || found.route.has_place != 0) return false;
    *route_id = pc_route_ids_for(state, &state->posts[slot])->route_id;
    return true;
}
