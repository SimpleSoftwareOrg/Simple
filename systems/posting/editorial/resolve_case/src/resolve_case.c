#include "systems/posting/editorial/resolve_case/resolve_case.h"

#include <string.h>

uint8_t resolve_case_next_step(const posts_entry *entry) {
    if (entry->state == EDITORIAL_POST_DRAFT) return RESOLVE_WORDS_NEXT_APPROVE;
    return entry->state == EDITORIAL_POST_STALE_STATE ? RESOLVE_WORDS_NEXT_EDIT : RESOLVE_WORDS_NEXT_NONE;
}

resolve_words_no resolve_case_no_second_send(const resolve_words_case *words, uint8_t mode) {
    if (words->is_edit != 0) return RESOLVE_WORDS_NO_EDIT_AGAIN;
    if (mode != EDITORIAL_MODE_API) return RESOLVE_WORDS_NO_DESK_AGAIN;
    if (words->is_withdrawn != 0) return RESOLVE_WORDS_NO_WITHDRAWN;
    return words->is_newer != 0 ? RESOLVE_WORDS_NO_NEWER : RESOLVE_WORDS_NO_CLEAR;
}

uint8_t resolve_case_channel(const posting_content_state *content, const publications_record *record, resolve_words_case *words) {
    posting_content_channel channel;
    words->is_by_hand = posting_content_by_hand(content, record->channel) ? 1u : 0u;
    if (!posting_content_channel_of(content, record->channel, &channel) || channel.has_desc == 0) return 0;
    if (record->mode != EDITORIAL_MODE_API) return channel.desc.service;
    words->can_edit = (channel.desc.flags & EDITORIAL_CHAN_CAN_EDIT) != 0 ? 1u : 0u;
    words->can_delete = (channel.desc.flags & EDITORIAL_CHAN_CAN_DELETE) != 0 ? 1u : 0u;
    return channel.desc.service;
}

editorial_pub_due_wanted resolve_case_due_again(const publications_record *record) {
    editorial_pub_due_wanted wanted = {.due_utc = record->due_utc, .revision = record->revision, .channel = record->channel,
                                       .mode = record->mode, .actor = EDITORIAL_PUB_ACTOR_PERSON};
    memcpy(wanted.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(wanted.post_id, record->post_id, EDITORIAL_ID_BYTES);
    return wanted;
}

editorial_pub_failed_report resolve_case_left(const publications_record *record, uint32_t person) {
    editorial_pub_failed_report report = {.person = person, .channel = record->channel,
                                          .actor = EDITORIAL_PUB_ACTOR_PERSON, .sender = EDITORIAL_PUB_ACTOR_PERSON};
    memcpy(report.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    return report;
}

editorial_pub_live_report resolve_case_online(const publications_record *record, uint32_t person, int64_t now_utc) {
    editorial_pub_live_report report = {.live_utc = now_utc, .person = person,
                                        .channel = record->channel, .actor = EDITORIAL_PUB_ACTOR_PERSON,
                                        .sender = EDITORIAL_PUB_ACTOR_PERSON};
    memcpy(report.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    return report;
}

editorial_pub_follow_op resolve_case_delete_again(const pub_follow_action *action) {
    editorial_pub_follow_op event = {.revision = action->revision, .operation = EDITORIAL_FOLLOW_OP_DELETE,
                                     .channel = action->channel, .remote_id_bytes = action->remote_id_bytes};
    memcpy(event.pub_id, action->pub_id, EDITORIAL_ID_BYTES);
    memcpy(event.old_pub_id, action->old_pub_id, EDITORIAL_ID_BYTES);
    memcpy(event.post_id, action->post_id, EDITORIAL_ID_BYTES);
    return event;
}
