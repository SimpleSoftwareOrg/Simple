#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

_Static_assert(POSTING_CONTENT_ROUTE_ID_BYTES == POSTING_BUTTON_BASE_MAX, "a button base is one route id");
_Static_assert(CALENDAR_TEXT_MAX == POSTING_APPROVAL_TITLE_MAX, "an approval covers the whole event title");

static uint8_t pc_event_why(const posting_content_post *post, const posting_content_event *event) {
    bool known = event != NULL && event->has_core != 0;
    if (!known) return posting_approval_has_no_event(post->event_id) ? POSTING_APPROVAL_OK : POSTING_APPROVAL_EVENT_GONE;
    if (event->status == POSTING_CONTENT_STATUS_CANCELLED) return POSTING_APPROVAL_EVENT_CANCELLED;
    if (event->status == POSTING_CONTENT_STATUS_COMPLETED) return POSTING_APPROVAL_EVENT_OVER;
    if (event->status != POSTING_CONTENT_STATUS_PUBLISHED) return POSTING_APPROVAL_EVENT_NOT_PUBLIC;
    return event->start_utc == post->event_start_utc ? POSTING_APPROVAL_OK : POSTING_APPROVAL_EVENT_MOVED;
}

static void pc_picture_urls(const posting_content_post *post, const posting_content_event *event,
                            core_str_t urls[EDITORIAL_IMAGES_MAX]) {
    for (uint8_t idx = 0; idx < post->image_count && event != NULL && event->has_images != 0; idx++) {
        const char *slot = post->images + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
        size_t used = pc_slot_variant_len(slot);
        const calendar_image_row *row = used > 0 ? pc_find_image_by_variant(event, slot, used) : NULL;
        if (row != NULL && row->url_len <= CALENDAR_IMAGE_URL_MAX) urls[idx] = (core_str_t){row->url, row->url_len};
    }
}

static bool pc_content_digest(const posting_content_post *post, const posting_content_event *event,
                              uint8_t out[POSTING_APPROVAL_CONTENT_BYTES]) {
    core_str_t urls[EDITORIAL_IMAGES_MAX] = {{NULL, 0}};
    posting_approval_content content = {.text = post->text, .text_bytes = post->text_bytes, .image_count = post->image_count,
                                 .images = post->images, .image_urls = urls, .lang = {post->lang[0], post->lang[1]}};
    if (post->image_count > EDITORIAL_IMAGES_MAX) return false;
    pc_picture_urls(post, event, urls);
    return posting_approval_content_hash(&content, out);
}

static const editorial_channel_desc *pc_desc_of(const posting_content_state *state, uint8_t channel) {
    if (channel < 1 || channel > POSTING_CONTENT_CHANNELS_CAP || state->channels[channel - 1u].has_desc == 0) return NULL;
    return &state->channels[channel - 1u].desc;
}

static bool pc_sends_event(const posting_content_state *state, uint8_t channel) {
    const editorial_channel_desc *desc = pc_desc_of(state, channel);
    return desc != NULL && desc->service == POSTING_CONTENT_SERVICE_WITH_EVENT;
}

static bool pc_replaces_live(const posting_content_state *state, const posting_content_post *post) {
    const editorial_channel_desc *desc = pc_desc_of(state, post->channel);
    return post->older_live != 0 && desc != NULL && (desc->flags & EDITORIAL_CHAN_CAN_EDIT) != 0;
}

static bool pc_current_hash(const posting_content_state *state, const posting_content_post *post,
                            const posting_content_event *event, posting_content_approval *dest) {
    uint8_t content[POSTING_APPROVAL_CONTENT_BYTES];
    posting_approval_facts facts = {.content = content, .button_status = dest->current.status,
                                    .button = {dest->current.address, dest->current.len},
                                    .sends_event = pc_sends_event(state, post->channel) ? 1u : 0u};
    if (event != NULL && event->has_core != 0) {
        facts.start_utc = event->start_utc;
        facts.end_utc = event->end_utc;
    }
    if (event != NULL && event->has_name != 0) facts.title = (core_str_t){event->name, event->name_len};
    facts.has_event = posting_approval_has_no_event(post->event_id) ? 0u : 1u;
    if (event != NULL && event->has_core != 0) facts.has_event = 1u;
    return pc_content_digest(post, event, content) && posting_approval_hash(&facts, dest->hash);
}

static uint8_t pc_edit_why(const posting_content_post *post, const posting_content_approval *found) {
    bool live_state = post->state == EDITORIAL_POST_APPROVED_STATE || post->state == EDITORIAL_POST_SCHEDULED_STATE;
    if (post->has_approval == 0 || !live_state) return POSTING_APPROVAL_NOT_APPROVED;
    if (post->approval_form == PC_FORM_OLD) return POSTING_APPROVAL_OLD_FORM;
    if (memcmp(&found->approved, &found->current, sizeof found->current) != 0) return POSTING_APPROVAL_BUTTON_CHANGED;
    if (found->has_hash != 0 && memcmp(found->hash, post->approved_hash, sizeof found->hash) == 0) return POSTING_APPROVAL_OK;
    return found->event_why != POSTING_APPROVAL_OK ? found->event_why : POSTING_APPROVAL_CONTENT_CHANGED;
}

static uint8_t pc_send_why(const posting_content_state *state, const posting_content_post *post,
                           const posting_content_approval *found) {
    if (found->edit_why == POSTING_APPROVAL_NOT_APPROVED || found->edit_why == POSTING_APPROVAL_OLD_FORM) {
        return found->edit_why;
    }
    if (found->event_why != POSTING_APPROVAL_OK) return found->event_why;
    if (found->edit_why != POSTING_APPROVAL_OK) return found->edit_why;
    if (post->approval_form != PC_FORM_SEND || pc_replaces_live(state, post)) return POSTING_APPROVAL_EDIT_ONLY;
    return POSTING_APPROVAL_OK;
}

static void pc_judge_pictures(const posting_content_state *state, const posting_content_post *post,
                              const posting_content_event *event, posting_content_approval *found) {
    core_str_t urls[EDITORIAL_IMAGES_MAX] = {{NULL, 0}};
    const editorial_channel_desc *desc = pc_desc_of(state, post->channel);
    posting_approval_pictures pictures = {.named = post->image_count};
    pictures.is_story = posting_content_post_story_of(state, post->post_id, post->channel);
    if (desc != NULL) pictures.service = desc->service;
    if (desc != NULL && (desc->flags & EDITORIAL_CHAN_IMAGE_UNLIMITED) == 0) pictures.set_max = desc->image_max;
    if (post->image_count <= EDITORIAL_IMAGES_MAX) pc_picture_urls(post, event, urls);
    for (uint8_t idx = 0; idx < EDITORIAL_IMAGES_MAX; idx++) {
        if (pc_url_matches_base(state, urls[idx].ptr, urls[idx].len)) pictures.ready += 1u;
    }
    found->picture_count = pictures.named;
    found->picture_max = posting_approval_pictures_max(&pictures);
    found->pictures_why = posting_approval_pictures_why(&pictures);
}

static void pc_judge_button(const posting_content_state *state, uint8_t channel, posting_content_approval *found) {
    if (found->send_why != POSTING_APPROVAL_OK || !pc_sends_event(state, channel)) return;
    if (found->current.status > POSTING_CONTENT_BUTTON_ADDRESS) found->send_why = POSTING_APPROVAL_BUTTON_UNUSABLE;
}

static void pc_note_post(const posting_content_post *post, posting_content_approval *dest) {
    memset(dest, 0, sizeof *dest);
    dest->revision = post->revision;
    dest->written_start_utc = post->event_start_utc;
    dest->approved = post->approved_button;
    dest->button_known = post->button_known;
    dest->lost_why = post->lost_why;
    dest->older_live = post->older_live;
    dest->is_live = post->is_live;
    if (post->approval_form == PC_FORM_EDIT) dest->for_edit = POSTING_CONTENT_EDIT_WITH_EVENT;
    if (post->approval_form == PC_FORM_EDIT_WITHOUT_EVENT) dest->for_edit = POSTING_CONTENT_EDIT_WITHOUT_EVENT;
}

void pc_check_approval(const posting_content_state *state, const posting_content_post *post,
                       posting_content_approval *dest) {
    uint32_t slot = pc_find_event(state, post->event_id);
    const posting_content_event *event = slot == PC_NO_SLOT ? NULL : &state->events[slot];
    const posting_content_route_ids *ids = pc_route_ids_for(state, post, post->channel);
    core_str_t slug = event == NULL ? (core_str_t){NULL, 0} : (core_str_t){event->slug, event->slug_len};
    pc_note_post(post, dest);
    if (event != NULL && event->has_core != 0) dest->event_start_utc = event->start_utc;
    posting_content_button_of(pc_route_id_of(ids, EDITORIAL_ROUTE_ID_OTHER), slug, &dest->current);
    dest->has_hash = pc_current_hash(state, post, event, dest) ? 1u : 0u;
    dest->event_why = pc_event_why(post, event);
    dest->edit_why = pc_edit_why(post, dest);
    dest->send_why = pc_send_why(state, post, dest);
    pc_judge_button(state, post->channel, dest);
    pc_judge_pictures(state, post, event, dest);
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

void pc_take_approval(posting_content_state *state, uint32_t slot, const uint8_t hash[EDITORIAL_HASH_BYTES]) {
    posting_content_post *post = &state->posts[slot];
    posting_content_approval found;
    pc_check_approval(state, post, &found);
    memcpy(post->approved_hash, hash, EDITORIAL_HASH_BYTES);
    memset(&post->approved_button, 0, sizeof post->approved_button);
    post->approval_form = PC_FORM_OLD;
    post->button_known = 0;
    post->lost_why = 0;
    post->has_approval = 1;
    post->state = EDITORIAL_POST_APPROVED_STATE;
    if (found.has_hash == 0 || memcmp(found.hash, hash, EDITORIAL_HASH_BYTES) != 0) return;
    post->approval_form = pc_replaces_live(state, post) ? PC_FORM_EDIT : PC_FORM_SEND;
    if (found.event_why != POSTING_APPROVAL_OK) post->approval_form = PC_FORM_EDIT_WITHOUT_EVENT;
    post->approved_button = found.current;
    post->button_known = 1;
}

void pc_drop_approval(posting_content_state *state, uint32_t slot) {
    posting_content_post *post = &state->posts[slot];
    posting_content_approval found;
    if (post->has_approval == 0) return;
    pc_check_approval(state, post, &found);
    post->lost_why = post->approval_form > PC_FORM_SEND ? found.edit_why : found.send_why;
    post->has_approval = 0;
    post->approval_form = PC_FORM_OLD;
    memset(post->approved_hash, 0, EDITORIAL_HASH_BYTES);
}
