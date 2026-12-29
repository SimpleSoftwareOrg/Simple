#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

_Static_assert((int)POSTING_SEND_ROUTE_ID_BUTTON == (int)EDITORIAL_ROUTE_ID_OTHER, "the button's base is the id without a kind of its own");
_Static_assert(CALENDAR_TEXT_MAX == POSTING_EVENT_BOOK_NAME_MAX, "a row holds a whole event title");
_Static_assert(POSTING_PICTURES_PER_POST == EDITORIAL_IMAGES_MAX, "a list holds every picture of a post");

static const editorial_channel_desc *pc_desc_of(const posting_content_state *state, uint8_t channel) {
    if (channel < 1 || channel > POSTING_CONTENT_CHANNELS_CAP || state->channels[channel - 1u].has_desc == 0) return NULL;
    return &state->channels[channel - 1u].desc;
}

bool pc_channel_has(const posting_content_state *state, uint8_t channel, uint16_t flag) {
    const editorial_channel_desc *desc = pc_desc_of(state, channel);
    return desc != NULL && (desc->flags & flag) != 0;
}

static posting_send_channel pc_send_channel(const posting_content_state *state, uint8_t channel) {
    const editorial_channel_desc *desc = pc_desc_of(state, channel);
    posting_send_channel dest = {.is_known = desc != NULL ? 1u : 0u};
    if (desc == NULL) return dest;
    dest.service = desc->service;
    dest.sends_event = desc->service == POSTING_CONTENT_SERVICE_WITH_EVENT ? 1u : 0u;
    dest.can_edit = pc_channel_has(state, channel, EDITORIAL_CHAN_CAN_EDIT) ? 1u : 0u;
    dest.picture_min = desc->image_min;
    if ((desc->flags & EDITORIAL_CHAN_IMAGE_UNLIMITED) == 0) dest.picture_max = desc->image_max;
    return dest;
}

posting_send_facts pc_facts_of(const posting_content_state *state, uint8_t channel) {
    posting_send_facts facts = {.posts = state->posts, .pubs = state->pubs, .events = state->events, .times = &state->times,
                                .names = &state->names, .places = &state->places, .pictures = &state->pictures, .image_base = posting_content_image_base(state),
                                .counts = state->changes, .zone = pc_zone_setting(&state->zone), .channel = pc_send_channel(state, channel)};
    facts.counts.prefix = posting_route_prefix_changes(&state->places, channel);
    return facts;
}

bool posting_content_picture_out(const posting_content_state *state, const posting_content_picture *picture,
                                 posting_route_address *dest) {
    const posting_send_facts facts = pc_facts_of(state, picture->channel);
    return posting_send_picture_out(&facts, picture, dest);
}

void pc_check_approval(const posting_content_state *state, const posting_content_post *post, posting_content_approval *dest) {
    const posting_send_facts facts = pc_facts_of(state, post->channel);
    posting_send_judge(&facts, post, dest);
}

bool pc_past_start(const posting_content_state *state, const posting_content_post *post, const posting_content_approval *found, int64_t due_utc) {
    const posting_send_facts facts = pc_facts_of(state, post->channel);
    return posting_send_past_start(&facts, post, found, due_utc);
}

bool posting_content_glance(const posting_content_state *state, const posting_content_post *post, posting_content_approval *dest) {
    const posting_send_facts facts = pc_facts_of(state, post->channel);
    return posting_send_glance(&facts, post, dest);
}

bool posting_content_approval_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                 posting_content_approval *dest) {
    uint32_t slot;
    if (state == NULL || post_id == NULL || dest == NULL) return false;
    slot = pc_find_post(state, post_id);
    if (slot == PC_NO_SLOT) return false;
    pc_check_approval(state, &state->posts[slot], dest);
    return true;
}

bool posting_content_is_beside_live(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = state == NULL || post_id == NULL ? PC_NO_SLOT : pc_find_post(state, post_id);
    posting_book_answer answer;
    uint8_t older;
    if (slot == PC_NO_SLOT) return false;
    answer = posting_book_out_of_text(state->pubs, &state->posts[slot]);
    older = posting_book_older_live(state->pubs, &state->posts[slot], &answer);
    return older != 0 && older != POSTING_CONTENT_LIVE_LEAVING;
}

const uint8_t *posting_content_unclear_pub(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                           uint32_t revision) {
    posting_book_send send = {.post_id = post_id, .revision = revision};
    return state == NULL || post_id == NULL ? NULL : posting_book_other_send(state->pubs, &send);
}

bool posting_content_is_looked_for(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t pub = state == NULL || pub_id == NULL ? PC_NO_SLOT : posting_book_find_pub(state->pubs, pub_id);
    return pub != PC_NO_SLOT && posting_book_is_looked_for(state->pubs[pub].state, state->pubs[pub].mode);
}

const posting_route_ids *posting_content_sent_place(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t pub = state == NULL || pub_id == NULL ? PC_NO_SLOT : posting_book_find_pub(state->pubs, pub_id);
    return pub == PC_NO_SLOT ? NULL : posting_book_sent_place(&state->pubs[pub]);
}

const uint8_t *posting_content_without_number(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = state == NULL || post_id == NULL ? PC_NO_SLOT : pc_find_post(state, post_id);
    if (slot == PC_NO_SLOT) return NULL;
    const posting_send_facts facts = pc_facts_of(state, state->posts[slot].channel);
    return posting_send_without_number(&facts, &state->posts[slot]);
}

bool posting_content_place_held(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t pub = posting_book_find_pub(state->pubs, pub_id);
    uint32_t post = pub == PC_NO_SLOT ? PC_NO_SLOT : posting_book_find_post(state->posts, state->pubs[pub].post_id);
    if (post == PC_NO_SLOT) return false;
    const posting_send_facts facts = pc_facts_of(state, state->pubs[pub].channel);
    return posting_send_stands_here(&facts, &state->posts[post], &state->pubs[pub]);
}

bool posting_content_goes_bare(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = state == NULL ? PC_NO_SLOT : pc_find_post(state, post_id);
    if (slot == PC_NO_SLOT) return false;
    const posting_send_facts facts = pc_facts_of(state, state->posts[slot].channel);
    return posting_send_goes_bare(&facts, &state->posts[slot]);
}

bool posting_content_waits_only_for(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const uint32_t pub = posting_book_find_pub(state->pubs, pub_id);
    const uint32_t post = pub == PC_NO_SLOT ? PC_NO_SLOT : posting_book_find_post(state->posts, state->pubs[pub].post_id);
    if (post == PC_NO_SLOT) return false;
    const posting_send_facts facts = pc_facts_of(state, state->posts[post].channel);
    return posting_send_waits_only_for(&facts, &state->posts[post], &state->pubs[pub]);
}

bool pc_take_approval(posting_content_state *state, uint32_t slot, const uint8_t hash[EDITORIAL_HASH_BYTES]) {
    const posting_send_facts facts = pc_facts_of(state, state->posts[slot].channel);
    return posting_send_take_approval(&facts, &state->posts[slot], hash);
}

void pc_drop_approval(posting_content_state *state, uint32_t slot, uint8_t new_state) {
    const posting_send_facts facts = pc_facts_of(state, state->posts[slot].channel);
    posting_send_drop_approval(&facts, &state->posts[slot], new_state);
}
