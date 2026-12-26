#include <string.h>

#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/stand_words/stand_words.h"

static bool event_is_news(const posting_view_facts *facts, const posts_entry *entry) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        if (memcmp(record->post_id, entry->post_id, EDITORIAL_ID_BYTES) == 0 && posting_rows_is_event_news(facts, record)) return true;
    }
    return false;
}

static bool is_not_found(const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *after = posting_alerts_after_live(facts->alerts, entry->post_id);
    if (posting_facts_is_gone(facts, entry->post_id)) return true;
    if (after == NULL) return false;
    return after->kind != POSTING_ALERT_POST_GONE || posting_facts_typed_number(facts, after->subject).len == 0u;
}

static post_stand stand_of(const posting_view_facts *facts, const posts_entry *entry, bool lacks_part) {
    const change_held_facts held = {.alerts = facts->alerts, .follow = facts->follow, .channels = facts->pubs->channels, .now_utc = facts->now_utc};
    const post_stand_source source = {.follow = facts->follow,
                                      .content = facts->content,
                                      .entry = entry,
                                      .pubs = pub_follow_list_of(facts->pubs),
                                      .held = change_held_by_channel(&held, entry->channel),
                                      .phase = posting_names_phase(facts, entry),
                                      .is_outdated = event_is_news(facts, entry),
                                      .is_not_found = is_not_found(facts, entry),
                                      .lacks_part = lacks_part};
    return post_stand_of(&source);
}

post_stand posting_facts_stand(const posting_view_facts *facts, const posts_entry *entry) {
    return stand_of(facts, entry, posting_view_lacks_part(facts, entry));
}

post_stand posting_facts_stand_of_a_message(const posting_view_facts *facts, const posts_entry *entry) {
    return stand_of(facts, entry, false);
}

static bool is_about(const post_stand *stand, const posting_alert_record *record) {
    if (record->kind == POSTING_ALERT_DRAFT_WAIT) return true;
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || stand->message == NULL) return false;
    return memcmp(stand->message->pub_id, record->subject, EDITORIAL_ID_BYTES) == 0;
}

static bool says_enough(const posting_view_facts *facts, const posting_alert_record *record, const post_stand *stand, uint8_t row) {
    if (record->kind == POSTING_ALERT_DRAFT_WAIT && stand->message != NULL && stand_words_changes_by_hand(&stand->facts)) return false;
    if (row == POST_STEP_ROW_ASK_AGAIN) return !pub_follow_deletion_refused(facts->follow, record->subject, record->channel);
    if (row == POST_STEP_ROW_EVENT_HIDDEN) return record->kind == POSTING_ALERT_PUB_ATTENTION;
    return row == POST_STEP_ROW_APPROVE_CHANGE && posting_facts_gone_step(facts, record).action == NULL;
}

bool posting_facts_has_to_go(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    post_stand stand;
    const post_step_row *row;
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || posting_facts_gone_step(facts, record).action == NULL) return false;
    stand = posting_facts_stand(facts, entry);
    row = post_step_of(&stand.facts);
    return is_about(&stand, record) && row != NULL && (row->kind == POST_STEP_DO_DELETE_THERE || row->kind == POST_STEP_DO_WITHDRAW);
}

bool posting_facts_put_stand_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const post_step_row *row;
    post_stand stand;
    if (entry == NULL || record->kind != POSTING_ALERT_PUB_ATTENTION || posting_facts_gone_step(facts, record).action == NULL) return false;
    stand = posting_facts_stand(facts, entry);
    row = post_step_of(&stand.facts);
    if (row == NULL || row->number != POST_STEP_ROW_APPROVE_CHANGE) return false;
    posting_view_buf_cstr(buf, held_words_step_of(HELD_WORDS_CAME).reason);
    return true;
}

static void put_stand_step(posting_view_buf *buf, const post_stand *stand, const stand_words_step *words, core_str_t number) {
    const char *why = stand_words_why(&stand->facts);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    if (why != NULL) posting_view_buf_cstr(buf, why);
    if (why != NULL) posting_view_buf_cstr(buf, "; ");
    if (number.len > 0u && stand_words_by_hand(words)) posting_view_put_look_first(buf, number, POSTING_LINES_LOOK_STEP);
    posting_view_buf_cstr(buf, words->todo);
    if (number.len > 0u && words->row == POST_STEP_ROW_CHANGE_REFUSED) {
        posting_view_buf_cstr(buf, "; if this post has another number, give resolve that number as message");
    }
    posting_view_buf_mark_step(buf, words->action);
}

static core_str_t number_of(const posting_view_facts *facts, const post_stand *stand) {
    return stand->message == NULL ? (core_str_t){NULL, 0} : posting_facts_typed_number(facts, stand->message->pub_id);
}

static void put_step_of(posting_view_buf *buf, const post_stand *stand, const char *action, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", action);
    if (strcmp(action, "resolve") == 0 && stand->record != NULL) posting_view_buf_part_id(buf, POSTING_PART_PUB, " pub_id=", stand->record->pub_id);
    else posting_view_buf_part_id(buf, POSTING_PART_OTHER, " post_id=", post_id);
}

bool posting_facts_put_week_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const stand_words_step *words;
    post_stand stand;
    if (entry == NULL || facts->follow == NULL || record->kind != POSTING_ALERT_WEEK_CHANGED) return false;
    stand = posting_facts_stand(facts, entry);
    words = stand.message == NULL ? NULL : stand_words_of_week(&stand.facts);
    if (words == NULL) return false;
    put_step_of(buf, &stand, words->action, entry->post_id);
    put_stand_step(buf, &stand, words, number_of(facts, &stand));
    return true;
}

static const stand_words_step *words_of(const posting_view_facts *facts, const posting_alert_record *record, const post_stand *stand) {
    const stand_words_step *words = is_about(stand, record) ? stand_words_of(&stand->facts) : NULL;
    return words == NULL || says_enough(facts, record, stand, words->row) ? NULL : words;
}

static bool may_keep_the_old(const posting_view_facts *facts, const posts_entry *entry, const stand_words_step *words) {
    if (words->row != POST_STEP_ROW_CHANGE_REFUSED || !posting_content_by_hand(facts->content, entry->channel)) return false;
    return posting_out_may_drop_text(facts->content, entry->post_id);
}

bool posting_facts_put_stand_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const stand_words_step *words;
    post_stand stand;
    if (entry == NULL || facts->follow == NULL || (record->kind != POSTING_ALERT_DRAFT_WAIT && record->kind != POSTING_ALERT_PUB_ATTENTION)) return false;
    stand = posting_facts_stand(facts, entry);
    words = words_of(facts, record, &stand);
    if (words == NULL) return false;
    put_step_of(buf, &stand, words->action, entry->post_id);
    put_stand_step(buf, &stand, words, number_of(facts, &stand));
    if (may_keep_the_old(facts, entry, words)) posting_view_buf_cstr(buf, "; or call reject if the old text is right");
    if (words->row != POST_STEP_ROW_CHANGE_REFUSED || posting_facts_typed_number(facts, record->subject).len == 0u) return true;
    posting_answer_lines_put_right_event(buf, facts->content, record);
    return true;
}
