#include <string.h>

#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/sent_place/sent_place.h"
#include "systems/posting/editorial/stand_words/stand_words.h"

static bool event_is_news(const posting_view_facts *facts, const posts_entry *entry) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        if (memcmp(record->post_id, entry->post_id, EDITORIAL_ID_BYTES) == 0 && posting_rows_is_event_news(facts, record)) return true;
    }
    return false;
}

static bool is_not_found(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const posting_alert_record *after = posting_alerts_after_live(facts->alerts, entry->post_id);
    if (posting_facts_is_gone(facts, entry->post_id)) return true;
    if (after == NULL) return false;
    return after->kind != POSTING_ALERT_POST_GONE || post_known_typed_number(&books, after->subject).len == 0u;
}

static post_stand stand_of(const posting_view_facts *facts, const posts_entry *entry, bool lacks_part) {
    const post_known_books books = posting_facts_books(facts);
    const change_held_facts held = {.alerts = facts->alerts, .follow = facts->follow, .channels = facts->pubs->channels, .now_utc = facts->now_utc};
    const post_stand_source source = {.follow = facts->follow,
                                      .content = facts->content,
                                      .entry = entry,
                                      .pubs = pub_follow_list_of(facts->pubs),
                                      .held = change_held_by_channel(&held, entry->channel),
                                      .phase = post_known_phase(&books, entry, facts->now_utc),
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
    return post_known_is_about(&stand, record) && row != NULL && (row->kind == POST_STEP_DO_DELETE_THERE || row->kind == POST_STEP_DO_WITHDRAW);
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

static core_str_t number_of(const posting_view_facts *facts, const post_stand *stand) {
    const post_known_books books = posting_facts_books(facts);
    return stand->message == NULL ? (core_str_t){NULL, 0} : post_known_typed_number(&books, stand->message->pub_id);
}

static bool put_week_of_a_waiting_post(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    static const lost_words_step READ = {.action = "show", .sends = POSTING_SENDS,
                                         .todo = "read the post: if its text is now wrong, call withdraw, then edit, approve and schedule;"
                                                 " if it is still right, leave it as it is"};
    const bool is_waiting = entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
    if (!is_waiting || posting_facts_is_online(facts, entry->post_id)) return false;
    posting_answer_lines_put_step(buf, &READ, entry->post_id);
    return true;
}

bool posting_facts_put_week_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const stand_words_step *words;
    post_stand stand;
    if (entry == NULL || facts->follow == NULL || record->kind != POSTING_ALERT_WEEK_CHANGED) return false;
    if (put_week_of_a_waiting_post(buf, facts, entry)) return true;
    stand = posting_facts_stand(facts, entry);
    words = stand.message == NULL ? NULL : stand_words_of_week(&stand.facts);
    if (words == NULL) return false;
    posting_answer_lines_put_step_of(buf, &stand, words->action, entry->post_id);
    posting_answer_lines_put_stand_step(buf, &stand, words, number_of(facts, &stand));
    return true;
}

typedef struct stand_choice_ask {
    const posting_view_facts *facts;
    const posts_entry *entry;
    const post_stand *stand;
    const stand_words_step *words;
} stand_choice_ask;

static bool put_stand_choice(posting_view_buf *buf, const stand_choice_ask *ask) {
    const lost_words_step denied = posting_answer_lines_guard_draft(
        (lost_words_step){.action = "approve"}, EDITORIAL_POST_DRAFT, POSTING_ANSWER_LINES_APPROVE_REFUSES, 0u);
    if (ask->words->row == POST_STEP_ROW_PLACE_MOVED && ask->entry->state == EDITORIAL_POST_DRAFT &&
        posting_facts_may_approve(ask->facts, ask->entry) == POSTING_APPROVE_REFUSES) {
        posting_answer_lines_put_step_of(buf, ask->stand, "reject", ask->entry->post_id);
        posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=", stand_words_why(&ask->stand->facts));
        posting_view_buf_cstr(buf, "; ");
        posting_view_buf_cstr(buf, denied.todo);
        return true;
    }
    posting_answer_lines_put_step_of(buf, ask->stand, ask->words->action, ask->entry->post_id);
    posting_answer_lines_put_stand_step(buf, ask->stand, ask->words, number_of(ask->facts, ask->stand));
    return false;
}

static const stand_words_step *wait_moved_words(const posting_view_facts *facts, const posts_entry *entry,
                                                post_stand *stand) {
    const sent_place_source place = {.content = facts->content};
    const stand_words_step *words;
    if (entry->state != EDITORIAL_POST_DRAFT || facts->follow == NULL || facts->pubs == NULL) return NULL;
    *stand = posting_facts_stand(facts, entry);
    if (stand->message == NULL || sent_place_stands(&place, stand->message) != SENT_PLACE_MOVED) return NULL;
    words = stand_words_of(&stand->facts);
    return words != NULL && words->row == POST_STEP_ROW_PLACE_MOVED ? words : NULL;
}

lost_words_step posting_facts_wait_stand_step(const posting_view_facts *facts, const posts_entry *entry) {
    post_stand stand;
    const stand_words_step *words = wait_moved_words(facts, entry, &stand);
    if (words == NULL) return (lost_words_step){0};
    return (lost_words_step){.action = "reject", .todo = posting_facts_may_approve(facts, entry) == POSTING_APPROVE_REFUSES
                                                             ? stand_words_why(&stand.facts) : words->todo};
}

bool posting_facts_put_wait_stand(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    post_stand stand;
    const stand_words_step *words = wait_moved_words(facts, entry, &stand);
    const stand_choice_ask ask = {.facts = facts, .entry = entry, .stand = &stand, .words = words};
    if (words == NULL) return false;
    (void)put_stand_choice(buf, &ask);
    return true;
}

static const stand_words_step *words_of(const posting_view_facts *facts, const posting_alert_record *record, const post_stand *stand) {
    const stand_words_step *words = post_known_is_about(stand, record) ? stand_words_of(&stand->facts) : NULL;
    return words == NULL || says_enough(facts, record, stand, words->row) ? NULL : words;
}

bool posting_facts_put_stand_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const stand_words_step *words;
    post_stand stand;
    if (entry == NULL || facts->follow == NULL || (record->kind != POSTING_ALERT_DRAFT_WAIT && record->kind != POSTING_ALERT_PUB_ATTENTION)) return false;
    stand = posting_facts_stand(facts, entry);
    words = words_of(facts, record, &stand);
    if (words == NULL) return false;
    if (put_stand_choice(buf, &(stand_choice_ask){.facts = facts, .entry = entry, .stand = &stand, .words = words})) return true;
    if (post_known_may_keep_the_old(&books, entry, words)) posting_view_buf_cstr(buf, "; or call reject if the old text is right");
    if (words->row != POST_STEP_ROW_CHANGE_REFUSED || post_known_typed_number(&books, record->subject).len == 0u) return true;
    posting_answer_lines_put_right_event(buf, facts->content, record);
    return true;
}
