#include "systems/posting/editorial/channel_side/channel_side.h"
#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"

const publications_record *posting_facts_own_pub(const posting_view_facts *facts, const posts_entry *entry) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (facts->pubs == NULL || !publications_key(entry->post_id, entry->revision, entry->channel, pub_id)) return NULL;
    return publications_by_id(facts->pubs, pub_id);
}

bool posting_facts_leaves_again(const posting_view_facts *facts, const posts_entry *entry) {
    const schedule_entry *plan;
    if (facts == NULL || entry == NULL || facts->schedule == NULL) return false;
    plan = schedule_find(facts->schedule, entry->post_id);
    if (plan == NULL || plan->revision != entry->revision) return false;
    return plan->fired == SCHEDULE_FIRED_AGAIN && plan->missed == 0u;
}

bool posting_facts_not_sent(const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *record;
    if (facts == NULL || entry == NULL) return false;
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    record = posting_facts_own_pub(facts, entry);
    if (record == NULL || record->state != EDITORIAL_PUB_FAILED_STATE) return false;
    if (posting_facts_leaves_again(facts, entry)) return false;
    return posting_rows_ahead(facts, entry) && !posting_rows_closed(facts, entry, record);
}

const posting_alert_record *posting_facts_refused_of(const posting_view_facts *facts, const posts_entry *entry) {
    return facts->alerts == NULL ? NULL : posting_alerts_refused_of(facts->alerts, entry->post_id);
}

void posting_facts_put_name_tail(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    posting_names_append_tail(buf, facts, entry, " channel_name=");
    posting_lines_put_row_end(buf);
}

bool posting_facts_failed_too_long(const posting_view_facts *facts, const publications_record *rec) {
    const posts_entry *entry = rec == NULL ? NULL : posts_find(facts->posts, rec->post_id);
    const publications_channel *channel = entry == NULL || facts->pubs == NULL ? NULL : publications_channel_of(facts->pubs, entry->channel);
    if (rec == NULL || rec->state != EDITORIAL_PUB_FAILED_STATE || entry == NULL) return false;
    if (posting_content_held_why(facts->content, rec->pub_id) == POSTING_CONTENT_NOT_HELD) return false;
    return posting_answer_lines_text_too_long(facts->content, entry, posts_text_of(facts->posts, entry->post_id),
                                              channel == NULL ? 0u : channel->mode);
}

void posting_facts_put_not_sent_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *refused = posting_facts_refused_of(facts, entry);
    const publications_record *own = posting_facts_own_pub(facts, entry);
    const post_known_books books = posting_facts_books(facts);
    posting_view_buf_part(buf, POSTING_PART_REASON, " reason=");
    if (refused != NULL) {
        posting_view_put_alert_reason(buf, facts, refused);
        posting_view_put_alert_action(buf, facts, refused);
    } else if (posting_facts_failed_too_long(facts, own)) {
        posting_answer_lines_put_too_long_row(buf, entry);
    } else {
        const lost_words_step step = failed_words_next(facts->content, entry->post_id, entry->state);
        post_known_put_failed_why(&books, buf, own);
        posting_answer_lines_put_step(buf, &step, entry->post_id);
    }
    posting_facts_put_name_tail(buf, facts, entry);
}

void posting_facts_put_not_sent_show(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *rec;
    if (!posting_facts_not_sent(facts, entry) || posting_facts_refused_of(facts, entry) != NULL) return;
    rec = posting_facts_own_pub(facts, entry);
    const failed_words_case item = {.told = publications_text(facts->pubs, rec), .http_status = rec->http_status,
                                    .actor = rec->actor, .held_why = posting_content_held_why(facts->content, rec->pub_id)};
    if (posting_facts_failed_too_long(facts, rec)) {
        posting_answer_lines_failed_show(buf, &item, entry->state, true);
        return;
    }
    const lost_words_step step = failed_words_next_shown(facts->content, entry->post_id, entry->state);
    failed_words_put_show(buf, &item, &step);
}

lost_words_step posting_facts_not_sent_step(const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *refused = posting_facts_refused_of(facts, entry);
    posting_parts parts = {0};
    char text[64] = {0};
    posting_view_buf buf = {.data = text, .cap = sizeof text - 1u, .parts = &parts};
    if (refused == NULL && posting_facts_failed_too_long(facts, posting_facts_own_pub(facts, entry))) {
        return posting_answer_lines_too_long_step(entry->state);
    }
    if (refused == NULL) return failed_words_next(facts->content, entry->post_id, entry->state);
    posting_view_put_alert_action(&buf, facts, refused);
    return (lost_words_step){.action = posting_answer_lines_alert_action_step(&buf, &parts, refused)};
}

lost_words_step posting_facts_hand_step(const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *record = posting_facts_own_pub(facts, entry);
    const pub_follow_left left = {.facts = {.follow = facts->follow, .pubs = facts->pubs, .content = facts->content},
                                  .entry = entry, .record = record};
    const bool is_unsent = record != NULL && pub_follow_left_unsent(&left);
    return posting_answer_lines_hand_step(facts->content, entry->post_id, record == NULL ? NULL : record->pub_id, is_unsent);
}

void posting_facts_put_side(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *record = entry == NULL ? NULL : posting_facts_own_pub(facts, entry);
    if (record == NULL || record->state == EDITORIAL_PUB_LIVE_STATE) return;
    posting_answer_lines_side_note(buf, facts->content, entry->channel);
}

bool posting_facts_put_not_changed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    const bool is_by_hand = posting_content_by_hand(facts->content, record->channel);
    if (!is_by_hand && !post_known_change_was_not_sent(&books, record)) return false;
    posting_answer_lines_put_not_changed_words(buf, is_by_hand);
    return true;
}
