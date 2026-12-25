#include "systems/posting/editorial/channel_side/channel_side.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"

static const publications_record *own_send(const posting_view_facts *facts, const posts_entry *entry) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (facts->pubs == NULL || !publications_key(entry->post_id, entry->revision, entry->channel, pub_id)) return NULL;
    return publications_by_id(facts->pubs, pub_id);
}

lost_words_step posting_facts_hand_step(const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *record = own_send(facts, entry);
    const pub_follow_left left = {.facts = {.follow = facts->follow, .pubs = facts->pubs, .content = facts->content},
                                  .entry = entry, .record = record};
    const bool is_for_a_hand = record != NULL && pub_follow_left_unsent(&left) && posting_out_way_is_free(facts->content, entry->post_id);
    if (!is_for_a_hand) return (lost_words_step){0};
    return (lost_words_step){.action = "resolve", .pub_id = record->pub_id,
                             .todo = "post it there by hand, show has the text and the pictures; then call resolve with outcome"
                                     " \"online\"; or call withdraw if nobody shall post it"};
}

void posting_facts_put_side(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *record = entry == NULL ? NULL : own_send(facts, entry);
    if (record == NULL || record->state == EDITORIAL_PUB_LIVE_STATE) return;
    posting_view_buf_part_end(buf);
    channel_side_put_note(buf, facts->content->channels[entry->channel - 1u].mode_said, entry->channel);
}

bool posting_facts_change_was_not_sent(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const publications_record *change;
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    if (entry == NULL || !publications_key(entry->post_id, entry->revision, record->channel, pub_id)) return false;
    change = publications_by_id(facts->pubs, pub_id);
    return change != NULL && change->state == EDITORIAL_PUB_FAILED_STATE && change->http_status == 0;
}

bool posting_facts_put_not_changed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const bool is_by_hand = posting_content_by_hand(facts->content, record->channel);
    if (!is_by_hand && !posting_facts_change_was_not_sent(facts, record)) return false;
    if (is_by_hand) posting_view_buf_cstr(buf, "this channel is worked by hand, so ");
    posting_view_buf_cstr(buf, "Simple did not change this post: the old text is still online, unless the message is gone");
    return true;
}
