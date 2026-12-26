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

void posting_facts_put_not_sent_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *refused = posting_facts_refused_of(facts, entry);
    posting_view_buf_part(buf, POSTING_PART_REASON, " reason=");
    if (refused == NULL) {
        const lost_words_step step = failed_words_next(facts->content, entry->post_id, entry->state);
        posting_view_put_failed_why(buf, facts, posting_facts_own_pub(facts, entry));
        posting_answer_lines_put_step(buf, &step, entry->post_id);
    } else {
        posting_view_put_alert_reason(buf, facts, refused);
        posting_view_put_alert_action(buf, facts, refused);
    }
    posting_facts_put_name_tail(buf, facts, entry);
}

void posting_facts_put_not_sent_show(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *rec;
    if (!posting_facts_not_sent(facts, entry) || posting_facts_refused_of(facts, entry) != NULL) return;
    rec = posting_facts_own_pub(facts, entry);
    const lost_words_step step = failed_words_next_shown(facts->content, entry->post_id, entry->state);
    const failed_words_case item = {.told = publications_text(facts->pubs, rec), .http_status = rec->http_status,
                                    .actor = rec->actor,
                                    .held_why = posting_content_held_why(facts->content, rec->pub_id)};
    failed_words_put_show(buf, &item, &step);
}

lost_words_step posting_facts_not_sent_step(const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *refused = posting_facts_refused_of(facts, entry);
    posting_parts parts = {0};
    char text[64] = {0};
    posting_view_buf buf = {.data = text, .cap = sizeof text - 1u, .parts = &parts};
    core_str_t action;
    if (refused == NULL) return failed_words_next(facts->content, entry->post_id, entry->state);
    posting_view_put_alert_action(&buf, facts, refused);
    posting_view_buf_part_end(&buf);
    action = posting_view_buf_part_of(&buf, POSTING_PART_ACTION);
    if (action.len == 0u && (parts.flags & POSTING_PARTS_FLAG_ACTION_MARKED) != 0u) {
        const char *name = posting_alerts_action(refused->kind, refused->reason, posting_alerts_has_post(refused)).name;
        if (name != NULL) action = core_str_from_cstr(name);
    }
    return (lost_words_step){.action = posting_lines_action_named(action)};
}

lost_words_step posting_facts_hand_step(const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *record = posting_facts_own_pub(facts, entry);
    const pub_follow_left left = {.facts = {.follow = facts->follow, .pubs = facts->pubs, .content = facts->content},
                                  .entry = entry, .record = record};
    const bool is_for_a_hand = record != NULL && pub_follow_left_unsent(&left) && posting_out_way_is_free(facts->content, entry->post_id);
    if (!is_for_a_hand) return (lost_words_step){0};
    return (lost_words_step){.action = "resolve", .pub_id = record->pub_id,
                             .todo = "post it there by hand, show has the text and the pictures; then call resolve with outcome"
                                     " \"online\"; or call withdraw if nobody shall post it"};
}

void posting_facts_put_side(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *record = entry == NULL ? NULL : posting_facts_own_pub(facts, entry);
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
