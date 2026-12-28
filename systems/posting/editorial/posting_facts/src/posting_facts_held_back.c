#include <string.h>

#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

static bool is_approved(const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static bool plan_is_open(const posting_view_facts *facts, const posts_entry *entry) {
    schedule_req request = {.actor = POSTS_ACTOR_PERSON, .fact = {.due_utc = facts->now_utc + 1, .revision = entry->revision, .channel = entry->channel}};
    schedule_result result;
    memcpy(request.fact.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    return facts->schedule != NULL && schedule_request(facts->schedule, &request, &result);
}

static bool is_corrected_by_hand(const posting_view_facts *facts, const held_words_case *item, uint8_t channel) {
    return item->text.is_change != 0 && item->text.own == POSTING_OUT_OWN_UNSENT && posting_content_by_hand(facts->content, channel);
}

static held_words_row row_of(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    held_words_case item;
    held_words_row row;
    if (!is_approved(entry) && entry->state != EDITORIAL_POST_STALE_STATE) return HELD_WORDS_NOTHING;
    if (!held_words_read(facts->content, entry->post_id, &item)) return HELD_WORDS_NOTHING;
    if (item.text.old_pub_id != NULL && post_known_typed_number(&books, item.text.old_pub_id).len > 0u) return HELD_WORDS_NOTHING;
    if (is_corrected_by_hand(facts, &item, entry->channel)) return HELD_WORDS_NOTHING;
    row = held_words_row_of(&item);
    return row == HELD_WORDS_SEND_REFUSED && plan_is_open(facts, entry) ? HELD_WORDS_NOTHING : row;
}

lost_words_step posting_facts_held_step(const posting_view_facts *facts, const posts_entry *entry) {
    const held_words_row row = row_of(facts, entry);
    const held_words_step held = held_words_step_of(row);
    return (lost_words_step){.action = held.action, .todo = held.todo, .sends = held.sends, .names_a_day = posting_answer_lines_held_names_a_day(row)};
}

void posting_facts_put_held_reason(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const held_words_row row = entry == NULL ? HELD_WORDS_NOTHING : row_of(facts, entry);
    const held_words_step held = held_words_step_of(row);
    if (held.reason == NULL || row == HELD_WORDS_TOO_LATE) {
        if (post_known_put_rule_why(&books, buf, entry)) posting_view_buf_cstr(buf, "; ");
        return;
    }
    posting_view_buf_cstr(buf, held.reason);
    posting_view_buf_cstr(buf, "; ");
}

static bool has_its_own_row(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    if (post_known_missed_of(&books, entry) != NULL || posting_facts_first(facts, entry).action != NULL) return true;
    return facts->alerts != NULL && posting_alerts_failed_of(facts->alerts, entry->post_id) != NULL;
}

bool posting_facts_is_held_back(const posting_view_facts *facts, const posts_entry *entry) {
    const held_words_row row = entry == NULL || !is_approved(entry) ? HELD_WORDS_NOTHING : row_of(facts, entry);
    return row != HELD_WORDS_NOTHING && row != HELD_WORDS_TOO_LATE && !has_its_own_row(facts, entry);
}

static bool was_left_online(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *old = publications_by_id(facts->pubs, record->subject);
    if (pub_follow_left_online(facts->follow, facts->pubs, record->subject) != NULL) return true;
    if (old == NULL || old->state != EDITORIAL_PUB_LIVE_STATE) return false;
    if (record->reason == POSTING_ALERT_REASON_CHANGE_REFUSED) return post_known_change_was_not_sent(&books, record);
    return record->reason == EDITORIAL_FOLLOW_ALERT_CHANGED;
}

bool posting_facts_text_is_dropped(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || facts->follow == NULL || facts->pubs == NULL) return false;
    if (entry == NULL || entry->state != EDITORIAL_POST_REJECTED_STATE || post_known_is_double(&books, record)) return false;
    return !post_known_tells_withdrawal(&books, record) && was_left_online(facts, record);
}

static bool needs_a_person(const posting_view_facts *facts, const posts_entry *entry) {
    const held_words_row row = row_of(facts, entry);
    if (row == HELD_WORDS_FREE) return entry->state == EDITORIAL_POST_SCHEDULED_STATE;
    return row != HELD_WORDS_LOOKS && row != HELD_WORDS_OLDER_PACK;
}

bool posting_facts_alerts_held_back(const posting_view_facts *facts, const posts_entry *entry) {
    if (!posting_facts_is_held_back(facts, entry) || !needs_a_person(facts, entry)) return false;
    for (uint32_t index = 0; facts->alerts != NULL && index < POSTING_ALERTS_CAP; index++) {
        const posting_alert_record *record = &facts->alerts->records[index];
        if (record->active == 0 || record->kind != POSTING_ALERT_PUB_ATTENTION || memcmp(record->post_id, entry->post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (posting_facts_left_online(facts, record)) return false;
    }
    return true;
}

static bool put_route_step(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    posting_alert_record old = {.kind = POSTING_ALERT_PUB_ATTENTION, .reason = EDITORIAL_FOLLOW_ALERT_CHANGED, .channel = entry->channel};
    held_words_case item;
    if (!held_words_read(facts->content, entry->post_id, &item) || item.text.old_pub_id == NULL) return false;
    memcpy(old.post_id, entry->post_id, sizeof old.post_id);
    memcpy(old.subject, item.text.old_pub_id, sizeof old.subject);
    return posting_facts_put_nowhere_change(buf, facts, &old);
}

static void put_held_do(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    lost_words_step step = posting_facts_held_step(facts, entry);
    if (put_route_step(buf, facts, entry)) return;
    if (posting_facts_all_days_quiet(facts, entry)) {
        step.todo = posting_answer_lines_all_quiet_todo(&step);
        if (step.names_a_day != 0u) step.sends = 0u;
    }
    posting_answer_lines_put_step(buf, &step, entry->post_id);
}

void posting_facts_put_held_back(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const held_words_step held = held_words_step_of(row_of(facts, entry));
    if (held.action == NULL) return;
    posting_view_buf_part_cstr(buf, POSTING_PART_REASON, " reason=", held.reason);
    put_held_do(buf, facts, entry);
    posting_facts_put_name_tail(buf, facts, entry);
}

bool posting_facts_put_held_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const lost_words_step step = entry == NULL ? (lost_words_step){0} : posting_facts_held_step(facts, entry);
    if (step.action == NULL) return false;
    posting_answer_lines_put_step(buf, &step, record->post_id);
    return true;
}
