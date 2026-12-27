#include <string.h>

#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/sent_words/sent_words.h"
#include "systems/posting/editorial/week_words/week_words.h"

_Static_assert((uint32_t)POSTING_PLANS_CAP >= (uint32_t)POSTS_CAP, "every post has room for its plan");

static bool posting_facts_name_has_term(const posting_view_facts *facts, const posts_entry *entry,
                                        const rules_text_answer *found) {
    const posting_content_event *event = posting_lines_event(facts->content, entry->event_id);
    uint8_t name_bytes[sizeof event->name];
    if (event == NULL || event->has_name == 0u || event->name_len > sizeof name_bytes) return false;
    memcpy(name_bytes, event->name, event->name_len);
    return rules_found_in_text(facts->rules, name_bytes, event->name_len, found);
}

static bool posting_facts_fill_rule(const posting_view_facts *facts, const posts_entry *entry,
                                    const rules_text_answer *answer, lost_words_rule *rule) {
    core_str_t text = posts_text_of(facts->posts, entry->post_id);
    if (answer->allowed != 0u) return false;
    if (answer->reason != RULES_REFUSE_RESTRICTED_TERM && answer->reason != RULES_REFUSE_PRICE) return false;
    *rule = (lost_words_rule){.text = text.ptr, .text_len = text.len, .match_offset = answer->match_offset,
                              .match_len = answer->match_len, .reason = rules_posting_reason(answer->reason),
                              .in_event_name = posting_facts_name_has_term(facts, entry, answer) ? 1u : 0u};
    return true;
}

static bool posting_facts_rule_check(const void *context, const posts_entry *entry, lost_words_rule *rule) {
    const posting_view_facts *facts = context;
    core_str_t text;
    rules_post_text_req request;
    rules_text_answer answer;
    if (facts == NULL || facts->rules == NULL || facts->posts == NULL || entry == NULL) return false;
    text = posts_text_of(facts->posts, entry->post_id);
    if (text.ptr == NULL || text.len == 0u) return false;
    request = (rules_post_text_req){.bytes = (const uint8_t *)text.ptr, .length = text.len, .channel = entry->channel};
    rules_check_post_text(facts->rules, &request, &answer);
    return posting_facts_fill_rule(facts, entry, &answer, rule);
}

post_known_books posting_facts_books(const posting_view_facts *facts) {
    if (facts == NULL) return (post_known_books){0};
    return (post_known_books){.content = facts->content, .posts = facts->posts, .pubs = facts->pubs,
                              .follow = facts->follow, .alerts = facts->alerts, .drafting = facts->drafting,
                              .rule_check = posting_facts_rule_check, .rule_context = facts};
}

static void put_failed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *failed) {
    const post_known_books books = posting_facts_books(facts);
    const posting_plan *plan = posting_plans_of(&facts->alerts->plans, failed->post_id);
    const publications_record *rec = plan == NULL ? NULL : publications_by_id(facts->pubs, plan->pub_id);
    if (rec == NULL) posting_alerts_put_reason(buf, failed);
    else post_known_put_failed_why(&books, buf, rec);
}

static void put_event_changed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const posting_content_event *event = entry == NULL ? NULL : posting_lines_event(facts->content, entry->event_id);
    const int64_t old_start_utc = post_known_start_online(&books, record);
    posting_alerts_put_reason(buf, record);
    if (event != NULL && event->has_core != 0 && old_start_utc > 0 && event->start_utc != old_start_utc) {
        (void)posting_names_append_time(buf, facts, old_start_utc, ": its start, from ");
        (void)posting_names_append_time(buf, facts, event->start_utc, " to ");
    }
    posting_view_buf_cstr(buf, post_known_lost_change(&books, record->post_id) == NULL
                                   ? "; the old text is still online" : "; it is not known whether the new text is online");
}

static uint8_t has_begun(const posting_view_facts *facts, const posts_entry *entry) {
    return posting_rows_ahead(facts, entry) ? 0u : 1u;
}

_Static_assert((int)POSTING_APPROVE_NOT_ASKED == (int)LIVE_WORDS_APPROVE_NOT_ASKED &&
               (int)POSTING_APPROVE_TAKES == (int)LIVE_WORDS_APPROVE_TAKES &&
               (int)POSTING_APPROVE_REFUSES == (int)LIVE_WORDS_APPROVE_REFUSES, "approve verdicts match");
_Static_assert((int)POSTING_APPROVE_NOT_ASKED == (int)POSTING_ANSWER_LINES_APPROVE_NOT_ASKED &&
               (int)POSTING_APPROVE_TAKES == (int)POSTING_ANSWER_LINES_APPROVE_TAKES &&
               (int)POSTING_APPROVE_REFUSES == (int)POSTING_ANSWER_LINES_APPROVE_REFUSES, "line verdicts match");

static uint8_t live_case_verdict(const posting_view_facts *facts, const posts_entry *entry,
                                 const live_words_case *item) {
    if (entry == NULL || entry->state != EDITORIAL_POST_DRAFT || item->can_edit == 0) {
        return POSTING_APPROVE_NOT_ASKED;
    }
    return posting_facts_may_approve(facts, entry);
}

live_words_case posting_facts_live_case(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    live_words_case item = {.reason = record->reason, .post_state = entry != NULL ? entry->state : 0u};
    item.is_kept = entry != NULL && posting_view_is_kept(facts, entry) ? 1u : 0u;
    item.is_begun = has_begun(facts, entry);
    item.is_ended = post_known_change_is_ended(&books, entry, record->channel);
    item.number = post_known_typed_number(&books, record->subject);
    item.is_typed = item.number.len > 0u ? 1u : 0u;
    item.is_withdrawn = post_known_tells_withdrawal(&books, record) ? 1u : 0u;
    item.is_apart = item.is_withdrawn != 0 && posting_answer_lines_is_for_a_new_post(facts->content, entry) ? 1u : 0u;
    post_known_note_rights(&books, &item, record);
    item.approve_verdict = live_case_verdict(facts, entry, &item);
    return item;
}

static void put_live_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const live_words_case item = posting_facts_live_case(facts, record);
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", live_words_action(&item));
    posting_view_buf_part_id(buf, POSTING_PART_OTHER, " post_id=", record->post_id);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    live_words_do(buf, &item);
    posting_view_buf_mark_step(buf, live_words_mark(&item));
    if (item.is_typed != 0 && item.can_edit != 0 && item.reason == POSTING_ALERT_REASON_EVENT) {
        posting_answer_lines_put_right_event(buf, facts->content, record);
    }
}

core_str_t posting_facts_typed_number(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const post_known_books books = posting_facts_books(facts);
    return post_known_typed_number(&books, pub_id);
}

pub_follow_next posting_facts_next_change(const posting_view_facts *facts, const uint8_t *post_id, uint8_t channel) {
    const pub_follow_facts asked = {.follow = facts->follow, .pubs = facts->pubs, .content = facts->content};
    if (facts->follow == NULL || facts->pubs == NULL) return (pub_follow_next){0};
    return pub_follow_next_change(&asked, post_id, channel);
}

bool posting_facts_is_for_a_person(const posting_view_facts *facts, const uint8_t *post_id, uint8_t channel) {
    posting_content_approval found;
    if (facts->content == NULL || !posting_content_approval_of(facts->content, post_id, &found)) return false;
    return found.edits_live != 0 && posting_facts_next_change(facts, post_id, channel).hold != PUB_FOLLOW_HOLD_NONE;
}

bool posting_facts_left_online(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || facts->follow == NULL || facts->pubs == NULL) return false;
    if (posting_facts_text_is_dropped(facts, record)) return false;
    if (pub_follow_left_online(facts->follow, facts->pubs, record->subject) != NULL) return true;
    return pub_follow_left_withdrawn(facts->follow, facts->pubs, record->subject) != NULL && post_known_is_beside_a_new_post(&books, record);
}

static void put_left_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *old = publications_by_id(facts->pubs, record->subject);
    posting_answer_lines_put_left_reason(buf, post_known_is_double(&books, record),
                                         publications_remote_id(facts->pubs, old));
}

static bool put_gone_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const lost_words_step step = posting_facts_gone_step(facts, record);
    if (step.action == NULL) return false;
    posting_answer_lines_put_step(buf, &step, record->post_id);
    return true;
}

static void put_left_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    const live_words_case item = posting_facts_live_case(facts, record);
    if (put_gone_action(buf, facts, record) || posting_facts_put_nowhere_change(buf, facts, record)) return;
    if (post_known_is_double(&books, record)) {
        posting_answer_lines_put_double_left(buf, &item, record->subject);
        posting_view_buf_mark_step(buf, "resolve");
        return;
    }
    if (item.is_typed == 0 && posting_facts_put_held_action(buf, facts, record)) return;
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", live_words_left_action(&item));
    posting_view_buf_part_id(buf, POSTING_PART_OTHER, " post_id=", record->post_id);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    live_words_left_do(buf, &item);
    posting_view_buf_mark_step(buf, live_words_left_mark(&item));
}

static void put_looks(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (record->kind != POSTING_ALERT_PUB_WAIT) return;
    sent_words_event event;
    sent_words_read(facts->content, record->subject, &event);
    sent_words_put_old(buf, &event);
    if (record->total == 0u) return;
    posting_answer_lines_put_looks_count(buf, record->total);
    (void)posting_names_append_time(buf, facts, posting_view_utc(record->last_us), ", last at ");
    posting_view_buf_cstr(buf, ", and could not settle it");
}

static bool put_not_deleted(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (posting_content_by_hand(facts->content, record->channel) || posting_facts_live_case(facts, record).can_delete == 0) return false;
    posting_answer_lines_put_not_deleted(buf);
    return true;
}

static bool put_not_asked(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (posting_answer_lines_is_refused_change(record)) return posting_facts_put_not_changed(buf, facts, record);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || record->reason != POSTING_ALERT_REASON_CANNOT_DELETE) return false;
    return put_not_deleted(buf, facts, record);
}

static bool put_typed_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    if (post_known_typed_number(&books, record->subject).len == 0u) return put_not_asked(buf, facts, record);
    if (posting_answer_lines_is_refused_change(record)) live_words_typed_change(buf);
    else if (post_known_is_left_typed(&books, record)) live_words_typed_left(buf);
    else if (record->kind == POSTING_ALERT_POST_GONE) live_words_typed_not_found(buf);
    else return false;
    return true;
}

static bool was_refused(const posting_view_facts *facts, const posting_alert_record *record) {
    return pub_follow_deletion_refused(facts->follow, record->subject, record->channel) && posting_facts_has_to_go(facts, record);
}

static posting_alert_record told_first(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    posting_alert_record told = *record;
    const bool is_news = told.reason == POSTING_ALERT_REASON_EVENT || told.reason == POSTING_ALERT_REASON_EVENT_HIDDEN ||
                         told.reason == POSTING_ALERT_REASON_ADDRESS;
    if (is_news && was_refused(facts, record)) told.reason = POSTING_ALERT_REASON_DELETE_REFUSED;
    else if (posting_facts_text_is_dropped(facts, record)) {
        told.reason = post_known_event_is_hidden(&books, record->post_id) ? POSTING_ALERT_REASON_EVENT_HIDDEN : POSTING_ALERT_REASON_EVENT;
    }
    else if (is_news && !post_known_is_beside_a_new_post(&books, record) &&
             post_known_tells_withdrawal(&books, record)) {
        told.reason = EDITORIAL_FOLLOW_ALERT_PERSON;
    }
    return told;
}

static void put_week_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const week_watch_state *week = facts->alerts == NULL ? NULL : &facts->alerts->week;
    const week_words_ask ask = {.post_id = record->post_id, .now_utc = facts->now_utc, .lead = ""};
    if (record->reason == POSTING_ALERT_REASON_WEEK_LEFT_OUT) week_words_put_left_out(buf, week);
    else (void)week_words_put(buf, week, &ask);
}

static bool put_short_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    if (posting_facts_put_stand_reason(buf, facts, record)) return true;
    if (record->kind == POSTING_ALERT_POST_FAILED || posting_facts_left_online(facts, record)) return false;
    return put_typed_reason(buf, facts, record) || post_known_put_answer_reason(&books, buf, record);
}

void posting_view_put_alert_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *shown) {
    const post_known_books books = posting_facts_books(facts);
    const posting_alert_record told = told_first(facts, shown);
    const posting_alert_record *record = &told;
    if (record->kind == POSTING_ALERT_WEEK_CHANGED) put_week_reason(buf, facts, record);
    else if (record->kind == POSTING_ALERT_APPROVAL_LOST) post_known_put_why(&books, buf, record);
    else if (put_short_reason(buf, facts, record)) return;
    else if (record->kind == POSTING_ALERT_POST_FAILED) put_failed(buf, facts, record);
    else if (posting_facts_left_online(facts, record)) put_left_reason(buf, facts, record);
    else if (posting_answer_lines_tells_a_changed_event(record)) put_event_changed(buf, facts, record);
    else posting_facts_put_why_missed(buf, facts, record);
    if (post_known_halted_deletion(&books, record)) posting_view_buf_cstr(buf, "; the message of this post is still online, its deletion waits");
    put_looks(buf, facts, record);
}

static bool put_picture_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = record->kind == POSTING_ALERT_DRAFT_WAIT ? posts_find(facts->posts, record->post_id) : NULL;
    if (entry == NULL || !posting_view_lacks_part(facts, entry)) return false;
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", posting_facts_next(facts, entry).action);
    posting_view_buf_part_id(buf, POSTING_PART_OTHER, " post_id=", record->post_id);
    posting_facts_put_need_wait(buf, facts, entry, true);
    return true;
}

static lost_words_step first_step(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    lost_words_step step = {0};
    if (posting_answer_lines_about_message(record)) step = posting_facts_deletion_step(facts, record);
    if (step.action != NULL || !posting_alerts_leads_to_text(record->kind, record->reason)) return step;
    step = lost_words_settle(facts->content, record->post_id);
    if (step.action != NULL) return step;
    step.pub_id = post_known_lost_change(&books, record->post_id);
    if (step.pub_id == NULL) return step;
    step.action = "resolve";
    step.todo = "look whether the new text is online and call resolve; after that, change the post only if its text is still wrong";
    return step;
}

static void lost_put_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record, const lost_words_step *step) {
    if (posting_facts_put_settle_first(buf, facts, record, step->pub_id)) return;
    posting_answer_lines_put_step(buf, step, record->post_id);
}

static bool put_known_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const lost_words_step first = posting_answer_lines_is_refused_change(record) ? (lost_words_step){0} : first_step(facts, record);
    if (first.action == NULL) return false;
    if (record->kind == POSTING_ALERT_PUB_ATTENTION && record->reason >= POSTING_ALERT_REASON_CHANGE_REFUSED) {
        posting_answer_lines_put_step(buf, &first, record->post_id);
    } else {
        lost_put_step(buf, facts, record, &first);
    }
    return true;
}

static bool put_waiting_deletion(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    if (!post_known_halted_deletion(&books, record)) return false;
    posting_alerts_put_halted_deletion(buf, record);
    posting_answer_lines_put_halted_bot(buf, facts->content, record);
    posting_view_buf_mark_action(buf, posting_alerts_action(record->kind, record->reason, posting_alerts_has_post(record)).name);
    return true;
}

static bool put_message_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    return posting_answer_lines_about_message(record) &&
           !posting_answer_lines_is_refused_change(record) && put_gone_action(buf, facts, record);
}

static bool put_dropped_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posting_alert_record told = told_first(facts, record);
    if (!posting_facts_text_is_dropped(facts, record)) return false;
    put_live_action(buf, facts, &told);
    return true;
}

static bool put_no_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const char *no_step = posting_rows_no_step(facts, record);
    if (no_step == NULL) return false;
    posting_answer_lines_put_no_action(buf, no_step);
    return true;
}

static bool has_live_words(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    if (!posting_alerts_has_post(record)) return false;
    return post_known_is_left_typed(&books, record) || live_words_covers(record->kind, record->reason);
}

static bool put_own_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (put_no_action(buf, facts, record) || put_dropped_action(buf, facts, record)) return true;
    if (posting_facts_left_online(facts, record)) {
        put_left_action(buf, facts, record);
        return true;
    }
    if (posting_facts_put_answer_step(buf, facts, record)) return true;
    if (put_message_action(buf, facts, record)) return true;
    if (put_known_step(buf, facts, record)) return true;
    if (put_waiting_deletion(buf, facts, record)) return true;
    if (!has_live_words(facts, record)) return false;
    put_live_action(buf, facts, record);
    return true;
}

static bool put_begun_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const bool is_gone = record->kind == POSTING_ALERT_POST_GONE;
    lost_words_step step = {.action = "show"};
    if (!is_gone && record->kind != POSTING_ALERT_REJECTED_AFTER) return false;
    if (posting_rows_ahead(facts, posts_find(facts->posts, record->post_id))) return false;
    step.todo = need_words_do(need_words_after_live(is_gone, true));
    lost_put_step(buf, facts, record, &step);
    return true;
}

static lost_words_step text_step(const posting_view_facts *facts, const posting_alert_record *record, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    lost_words_step step = {0};
    if (!posting_answer_lines_about_text(record, entry)) return step;
    step = posting_facts_first(facts, entry);
    if (step.action == NULL && record->kind == POSTING_ALERT_POST_FAILED) step = posting_facts_hand_step(facts, entry);
    if (step.action == NULL) step = posting_facts_held_step(facts, entry);
    if (step.action != NULL || record->kind == POSTING_ALERT_POST_MISSED) return step;
    if (record->kind == POSTING_ALERT_POST_FAILED) return failed_words_next(facts->content, entry->post_id, entry->state);
    step = posting_facts_text_next(facts, entry);
    post_known_rule_step(&books, entry, &step);
    return posting_answer_lines_is_waiting_draft(record, entry) && strcmp(step.action, "approve") == 0
               ? (lost_words_step){0} : step;
}

lost_words_step posting_facts_missed_step(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    lost_words_step step = posting_facts_first(facts, entry);
    if (step.action != NULL && post_known_settle_shows(&books, step.pub_id)) step.action = "show";
    if (step.action == NULL) step = posting_facts_held_step(facts, entry);
    if (step.action != NULL) return step;
    return (lost_words_step){.action = "schedule", .todo = posting_alerts_advice(POSTING_ALERT_POST_MISSED)};
}

void posting_view_put_alert_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *shown) {
    const posting_alert_record told = told_first(facts, shown);
    const posting_alert_record *record = &told;
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    lost_words_step step = {0};
    if (posting_facts_put_stand_action(buf, facts, shown) || posting_facts_put_week_action(buf, facts, shown)) return;
    if (put_own_action(buf, facts, record) || put_picture_step(buf, facts, record) || put_begun_step(buf, facts, record)) return;
    if (entry != NULL) step = text_step(facts, record, entry);
    if (step.action != NULL) {
        lost_put_step(buf, facts, record, &step);
        return;
    }
    if (posting_answer_lines_mark_missed(buf, record)) return;
    posting_alerts_put_action(buf, record);
    posting_view_buf_mark_action(buf, posting_alerts_action(record->kind, record->reason, posting_alerts_has_post(record)).name);
    if (record->kind == POSTING_ALERT_CHANNEL_HALTED) posting_answer_lines_put_halted_bot(buf, facts->content, record);
}

static void put_lost_do(posting_view_buf *buf, const posting_view_facts *facts,
                        const posting_alert_record *record, const posts_entry *entry) {
    const lost_words_step step = text_step(facts, record, entry);
    posting_lines_put_row_end(buf);
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, "do: ", step.todo);
    posting_view_buf_mark_step(buf, step.action);
}

void posting_view_put_lost_plan(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    bool lost = false;
    const posting_alert_record *record = post_known_lost_or_failed(&books, entry, &lost);
    if (record == NULL) {
        posting_facts_put_not_sent_show(buf, facts, entry);
        return;
    }
    if (lost && post_known_is_being_sent(&books, entry)) return;
    posting_view_buf_part(buf, POSTING_PART_OTHER, lost ? "plan lost" : "not sent");
    (void)posting_names_append_time(buf, facts, record->due_utc, ", it was planned for ");
    posting_view_buf_cstr(buf, ": ");
    posting_view_put_alert_reason(buf, facts, record);
    if (!lost && posting_rows_no_step(facts, record) == NULL) put_lost_do(buf, facts, record, entry);
    posting_lines_put_row_end(buf);
}

void posting_view_put_refused(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *record = posting_facts_refused_of(facts, entry);
    if (record == NULL) return;
    posting_view_buf_part(buf, POSTING_PART_OTHER, "refused: ");
    posting_view_put_alert_reason(buf, facts, record);
    posting_view_put_alert_action(buf, facts, record);
    posting_lines_put_row_end(buf);
}
