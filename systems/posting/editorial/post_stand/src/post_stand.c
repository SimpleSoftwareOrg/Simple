#include "systems/posting/editorial/post_stand/post_stand.h"

#include <string.h>

#include "systems/posting/editorial/post_stand/src/post_stand_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/sent_place/sent_place.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static uint64_t post_stand_prefix_of(const uint8_t ident[EDITORIAL_ID_BYTES]) {
    uint64_t prefix = 0;
    memcpy(&prefix, ident, sizeof prefix);
    return prefix;
}

static bool is_message_of(const post_stand_source *source, const publications_record *record, uint64_t post_prefix) {
    if (record == NULL || post_stand_prefix_of(record->post_id) != post_prefix) return false;
    if (memcmp(record->post_id, source->entry->post_id, EDITORIAL_ID_BYTES) != 0) return false;
    if (record->state != EDITORIAL_PUB_LIVE_STATE || record->channel != source->entry->channel) return false;
    return pub_follow_mark_for(source->follow, record->pub_id, record->channel) == NULL;
}

bool post_stand_may_change(const post_stand_source *source, const publications_record *message) {
    const sent_place_source place = {.content = source->content};
    if (message->mode != EDITORIAL_MODE_API) return false;
    return sent_place_channel_can(source->content, source->entry->channel, EDITORIAL_CHAN_CAN_EDIT) && sent_place_holds(&place, message);
}

static bool may_change_what_came(const post_stand_source *source, const publications_record *message, const posting_content_approval *found) {
    if (found->approve_again == 0 || found->lost_why != POSTING_APPROVAL_OLD_CAME || !post_stand_may_change(source, message)) return false;
    return !pub_follow_deletion_waits(source->follow, message->pub_id, message->channel);
}

static uint8_t wanted_of(const post_stand_source *source, const publications_record *message, const posting_content_approval *found) {
    const bool is_approved = post_stand_is_approved(source->entry);
    const bool has_ended = post_stand_is_cancelled(found) || source->entry->state == EDITORIAL_POST_WITHDRAWN_STATE;
    const bool is_for_a_new_post = found->older_live >= POSTING_CONTENT_LIVE_KEPT && found->edits_live == 0;
    if (has_ended || pub_follow_list_newer_is_out(&source->pubs, source->follow, message)) return POST_STEP_WANTED_NOTHING;
    if (may_change_what_came(source, message, found)) return POST_STEP_WANTED_THIS;
    if (!is_for_a_new_post && !pub_follow_withdrawal_stands(source->follow, message->pub_id, message->channel)) return POST_STEP_WANTED_THIS;
    return is_approved ? POST_STEP_WANTED_NEWER : POST_STEP_WANTED_NOTHING;
}

static uint8_t deletion_of(const pub_follow_state *follow, const publications_record *message) {
    if (pub_follow_deletion_waits(follow, message->pub_id, message->channel)) return POST_STEP_DELETION_RUNS;
    if (pub_follow_deletion_lost(follow, message->pub_id, message->channel)) return POST_STEP_DELETION_LOST;
    if (pub_follow_deletion_refused(follow, message->pub_id, message->channel) ||
        pub_follow_waits_for_a_person(follow, message->pub_id, message->channel)) return POST_STEP_DELETION_BY_HAND;
    return POST_STEP_DELETION_NONE;
}

static uint8_t right_of(const post_stand_source *source, const publications_record *message, uint16_t flag) {
    if (message->mode != EDITORIAL_MODE_API) return POST_STEP_NO;
    return sent_place_channel_can(source->content, source->entry->channel, flag) ? POST_STEP_YES : POST_STEP_NO;
}

static uint8_t number_of(const post_stand_source *source, const publications_record *message) {
    if (pub_follow_list_is_typed(&source->pubs, message)) return POST_STEP_NUMBER_TYPED;
    return message->mode == EDITORIAL_MODE_API && message->remote_id_bytes == 0 ? POST_STEP_NUMBER_UNKNOWN : POST_STEP_NUMBER_KNOWN;
}

static void note_message(const post_stand_source *source, const publications_record *message, const posting_content_approval *found, uint8_t *value) {
    const sent_place_source place = {.content = source->content};
    value[POST_STEP_MESSAGE] = source->is_not_found ? POST_STEP_MESSAGE_NOT_FOUND : POST_STEP_MESSAGE_ONLINE;
    value[POST_STEP_WANTED] = wanted_of(source, message, found);
    value[POST_STEP_NUMBER] = number_of(source, message);
    value[POST_STEP_CAN_EDIT] = right_of(source, message, EDITORIAL_CHAN_CAN_EDIT);
    value[POST_STEP_CAN_DELETE] = right_of(source, message, EDITORIAL_CHAN_CAN_DELETE);
    value[POST_STEP_DELETION] = value[POST_STEP_WANTED] == POST_STEP_WANTED_THIS ? POST_STEP_DELETION_NONE : deletion_of(source->follow, message);
    if (!sent_place_holds(&place, message)) value[POST_STEP_PLACE] = found->route.has_place != 0 ? POST_STEP_PLACE_MOVED : POST_STEP_PLACE_NONE;
}

static const publications_record *message_of(const post_stand_source *source, const posting_content_approval *found) {
    const publications_record *newest = NULL;
    const uint64_t post_prefix = post_stand_prefix_of(source->entry->post_id);
    for (uint32_t index = 0; index < source->pubs.count; index++) {
        const publications_record *record = pub_follow_list_at(&source->pubs, index);
        if (!is_message_of(source, record, post_prefix)) continue;
        if (wanted_of(source, record, found) != POST_STEP_WANTED_THIS) return record;
        if (newest == NULL || record->revision > newest->revision) newest = record;
    }
    return newest;
}

static bool has_no_place(const post_stand_source *source, const post_stand *stand) {
    const uint8_t *post_id = source->entry->post_id;
    if (posting_content_waits_for_its_place(source->content, post_id)) return true;
    return stand->record == NULL && posting_content_goes_nowhere(source->content, post_id);
}

static void note_no_message(const post_stand_source *source, const post_stand *stand, uint8_t *value) {
    const uint8_t may_be = POST_STEP_RECORD_OUT | POST_STEP_RECORD_LOST | POST_STEP_RECORD_JOB;
    const bool is_out = (value[POST_STEP_RECORD] & may_be) != 0;
    value[POST_STEP_MESSAGE] = is_out ? POST_STEP_MESSAGE_MAYBE : POST_STEP_MESSAGE_NONE;
    value[POST_STEP_WANTED] = value[POST_STEP_TEXT] == POST_STEP_TEXT_APPROVED ? POST_STEP_WANTED_NEWER : POST_STEP_WANTED_NOTHING;
    if (has_no_place(source, stand)) value[POST_STEP_PLACE] = POST_STEP_PLACE_NONE;
}

post_stand post_stand_of(const post_stand_source *source) {
    static const post_step_facts PLAIN = {{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}};
    post_stand stand = {.facts = PLAIN};
    posting_content_approval found;
    uint8_t *value = stand.facts.value;
    if (!posting_content_approval_of(source->content, source->entry->post_id, &found)) found = (posting_content_approval){0};
    stand.message = message_of(source, &found);
    stand.record = post_stand_record(source, stand.message);
    value[POST_STEP_TEXT] = post_stand_text(source, stand.message, &found);
    value[POST_STEP_RECORD] = post_stand_record_state(source, &stand, &found);
    value[POST_STEP_EVENT] = post_stand_event(source, &found);
    if (source->held != CHANGE_HELD_NOT) value[POST_STEP_CHANNEL] = source->held == CHANGE_HELD_PAUSED ? POST_STEP_CHANNEL_PAUSE : POST_STEP_CHANNEL_OFF;
    if (stand.message != NULL) note_message(source, stand.message, &found, value);
    else note_no_message(source, &stand, value);
    if (source->lacks_part && value[POST_STEP_MESSAGE] == POST_STEP_MESSAGE_NONE) value[POST_STEP_READY] = POST_STEP_READY_LACKS_PART;
    return stand;
}
