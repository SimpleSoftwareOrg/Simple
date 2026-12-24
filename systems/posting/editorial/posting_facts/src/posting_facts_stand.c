#include <string.h>

#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/stand_words/stand_words.h"

static bool event_is_news(const posting_view_facts *facts, const posts_entry *entry) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        if (memcmp(record->post_id, entry->post_id, EDITORIAL_ID_BYTES) == 0 && posting_rows_is_event_news(facts, record)) return true;
    }
    return false;
}

post_stand posting_facts_stand(const posting_view_facts *facts, const posts_entry *entry) {
    const change_held_facts held = {.alerts = facts->alerts, .follow = facts->follow, .now_utc = facts->now_utc};
    const post_stand_source source = {.facts = {.follow = facts->follow, .pubs = facts->pubs, .content = facts->content},
                                      .entry = entry,
                                      .held = change_held_by_channel(&held, entry->channel),
                                      .phase = posting_names_phase(facts, entry),
                                      .is_outdated = event_is_news(facts, entry),
                                      .is_not_found = posting_facts_is_gone(facts, entry->post_id) ||
                                                      posting_alerts_after_live(facts->alerts, entry->post_id) != NULL,
                                      .lacks_part = posting_view_lacks_part(facts, entry)};
    return post_stand_of(&source);
}

static bool is_about(const post_stand *stand, const posting_alert_record *record) {
    if (record->kind == POSTING_ALERT_DRAFT_WAIT) return true;
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || stand->message == NULL) return false;
    return memcmp(stand->message->pub_id, record->subject, EDITORIAL_ID_BYTES) == 0;
}

static bool is_draft_of_a_change(const posting_alert_record *record, const post_stand *stand) {
    if (record->kind != POSTING_ALERT_DRAFT_WAIT || stand->message == NULL) return false;
    return stand->facts.value[POST_STEP_NUMBER] == POST_STEP_NUMBER_TYPED || stand->facts.value[POST_STEP_EVENT] == POST_STEP_EVENT_COMPLETED;
}

static bool says_enough(const posting_view_facts *facts, const posting_alert_record *record, uint8_t row) {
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
    post_stand stand;
    if (entry == NULL || record->kind != POSTING_ALERT_PUB_ATTENTION || posting_facts_gone_step(facts, record).action == NULL) return false;
    stand = posting_facts_stand(facts, entry);
    if (post_step_of(&stand.facts)->id != POST_STEP_ROW_APPROVE_CHANGE) return false;
    posting_view_buf_cstr(buf, held_words_step_of(HELD_WORDS_CAME).reason);
    return true;
}

static void put_stand_step(posting_view_buf *buf, const post_stand *stand, const stand_words_step *words, core_str_t number) {
    const char *why = stand_words_why(&stand->facts);
    posting_view_buf_cstr(buf, " do=");
    if (why != NULL) posting_view_buf_cstr(buf, why);
    if (why != NULL) posting_view_buf_cstr(buf, "; ");
    if (number.len > 0u && stand_words_by_hand(words)) posting_view_put_look_first(buf, number, POSTING_LINES_LOOK_STEP);
    posting_view_buf_cstr(buf, words->todo);
    if (number.len > 0u && words->row == POST_STEP_ROW_CHANGE_REFUSED) {
        posting_view_buf_cstr(buf, "; if this post has another number, give resolve that number as message");
    }
}

bool posting_facts_put_stand_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const stand_words_step *words;
    post_stand stand;
    if (entry == NULL || facts->follow == NULL || (record->kind != POSTING_ALERT_DRAFT_WAIT && record->kind != POSTING_ALERT_PUB_ATTENTION)) return false;
    stand = posting_facts_stand(facts, entry);
    words = is_about(&stand, record) ? stand_words_of(&stand.facts) : NULL;
    if (words == NULL || (!is_draft_of_a_change(record, &stand) && says_enough(facts, record, words->row))) return false;
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, words->action);
    if (strcmp(words->action, "resolve") == 0 && stand.record != NULL) posting_view_buf_id(buf, " pub_id=", stand.record->pub_id);
    else posting_view_buf_id(buf, " post_id=", entry->post_id);
    put_stand_step(buf, &stand, words, stand.message == NULL ? (core_str_t){NULL, 0} : posting_facts_typed_number(facts, stand.message->pub_id));
    if (words->row == POST_STEP_ROW_CHANGE_REFUSED && posting_facts_typed_number(facts, record->subject).len > 0u) posting_facts_put_right_event(buf, facts, record);
    return true;
}
