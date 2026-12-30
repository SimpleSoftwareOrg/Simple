#include "systems/posting/editorial/channel_side/channel_side.h"
#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"

bool posting_facts_not_sent(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *record;
    if (facts == NULL || entry == NULL) return false;
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    record = post_known_own_pub(&books, entry);
    if (record == NULL || record->state != EDITORIAL_PUB_FAILED_STATE) return false;
    if (posting_facts_leaves_again(facts, entry)) return false;
    return post_known_is_ahead(&books, entry, facts->now_utc) && !posting_rows_closed(facts, entry, record);
}

void posting_facts_put_not_sent_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const posting_alert_record *refused = post_known_refused_of(&books, entry);
    const publications_record *own = post_known_own_pub(&books, entry);
    posting_view_buf_part(buf, POSTING_PART_REASON, " reason=");
    if (refused != NULL) {
        posting_view_put_alert_reason(buf, facts, refused);
        posting_view_put_alert_action(buf, facts, refused);
    } else {
        post_known_put_failed_row(&books, buf, entry, own);
    }
    posting_facts_put_name_tail(buf, facts, entry);
}

void posting_facts_put_not_sent_show(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    if (!posting_facts_not_sent(facts, entry) || post_known_refused_of(&books, entry) != NULL) return;
    post_known_put_failed_show(&books, buf, entry, post_known_own_pub(&books, entry));
}

lost_words_step posting_facts_not_sent_step(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const posting_alert_record *refused = post_known_refused_of(&books, entry);
    posting_parts parts = {0};
    char text[64] = {0};
    posting_view_buf buf = {.data = text, .cap = sizeof text - 1u, .parts = &parts};
    if (refused == NULL && post_known_failed_too_long(&books, post_known_own_pub(&books, entry))) {
        return posting_answer_lines_too_long_step(entry->state);
    }
    if (refused == NULL) return failed_words_next(facts->content, entry->post_id, entry->state);
    posting_view_put_alert_action(&buf, facts, refused);
    return (lost_words_step){.action = posting_answer_lines_alert_action_step(&buf, &parts, refused)};
}

lost_words_step posting_facts_hand_step(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *record = post_known_own_pub(&books, entry);
    const pub_follow_left left = {.facts = {.follow = facts->follow, .pubs = facts->pubs, .content = facts->content},
                                  .entry = entry, .record = record};
    const bool is_unsent = record != NULL && pub_follow_left_unsent(&left);
    return posting_answer_lines_hand_step(facts->content, entry->post_id, record == NULL ? NULL : record->pub_id, is_unsent);
}
