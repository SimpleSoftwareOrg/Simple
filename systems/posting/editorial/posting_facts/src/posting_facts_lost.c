#include <string.h>

#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/sent_place/sent_place.h"
#include "systems/posting/editorial/sent_words/sent_words.h"
#include "systems/posting/editorial/week_words/week_words.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"

_Static_assert((uint32_t)POSTING_PLANS_CAP >= (uint32_t)POSTS_CAP, "every post has room for its plan");

static void put_why(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *lost) {
    const posting_plan *held = posting_plans_lost(&facts->alerts->plans, lost->post_id);
    lost_words_plan plan = {.content = facts->content, .post_id = lost->post_id, .stale_reason = lost->reason};
    if (held != NULL) plan.approved_start_utc = held->approved_start_utc;
    lost_words_why(buf, &plan);
}

static void put_failed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *failed) {
    const posting_plan *plan = posting_plans_of(&facts->alerts->plans, failed->post_id);
    const publications_record *rec = plan == NULL ? NULL : publications_by_id(facts->pubs, plan->pub_id);
    if (rec == NULL) posting_alerts_put_reason(buf, failed);
    else posting_view_put_failed_why(buf, facts, rec);
}

const uint8_t *posting_facts_lost_change(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t count = publications_count(facts->pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(facts->pubs, index);
        if (record == NULL || record->due_utc != 0 || !pub_follow_is_unclear(facts->follow, record)) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0) return record->pub_id;
    }
    return NULL;
}

static void put_event_changed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const posting_content_event *event = entry == NULL ? NULL : posting_lines_event(facts->content, entry->event_id);
    const int64_t old_start_utc = posting_rows_start_online(facts, record);
    posting_alerts_put_reason(buf, record);
    if (event != NULL && event->has_core != 0 && old_start_utc > 0 && event->start_utc != old_start_utc) {
        (void)posting_names_append_time(buf, facts, old_start_utc, ": its start, from ");
        (void)posting_names_append_time(buf, facts, event->start_utc, " to ");
    }
    posting_view_buf_cstr(buf, posting_facts_lost_change(facts, record->post_id) == NULL
                                   ? "; the old text is still online" : "; it is not known whether the new text is online");
}

static void note_rights(live_words_case *item, const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *pub = publications_by_id(facts->pubs, record->subject);
    const bool can_edit = sent_place_channel_can(facts->content, record->channel, EDITORIAL_CHAN_CAN_EDIT);
    item->is_moved = 0u;
    if (pub != NULL) item->is_moved = sent_place_stands(&(sent_place_source){.content = facts->content}, pub);
    if (item->is_moved != 0) {
        if (!can_edit) item->is_moved = 0u;
        return;
    }
    item->can_edit = can_edit ? 1u : 0u;
    if (item->is_typed != 0) return;
    item->can_delete = sent_place_channel_can(facts->content, record->channel, EDITORIAL_CHAN_CAN_DELETE) ? 1u : 0u;
}

static uint8_t has_begun(const posting_view_facts *facts, const posts_entry *entry) {
    return posting_rows_ahead(facts, entry) ? 0u : 1u;
}

static uint8_t change_is_ended(const posting_view_facts *facts, const posts_entry *entry, uint8_t channel) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *change;
    if (entry == NULL || !publications_key(entry->post_id, entry->revision, channel, pub_id)) return 0u;
    change = publications_by_id(facts->pubs, pub_id);
    return change != NULL && change->due_utc == 0 && change->state == EDITORIAL_PUB_FAILED_STATE ? 1u : 0u;
}

void posting_facts_put_right_event(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    sent_words_event event;
    sent_words_read(facts->content, record->subject, &event);
    sent_words_put_event(buf, &event, "; corrected, the post is for ");
}

static bool is_for_a_new_post(const posting_view_facts *facts, const posts_entry *entry) {
    posting_content_approval found;
    if (entry == NULL || posting_lines_text_is_kept(entry->state)) return true;
    return !posting_content_approval_of(facts->content, entry->post_id, &found) || found.edits_live == 0;
}

live_words_case posting_facts_live_case(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    live_words_case item = {.reason = record->reason, .post_state = entry != NULL ? entry->state : 0u};
    item.is_kept = entry != NULL && posting_view_is_kept(facts, entry) ? 1u : 0u;
    item.is_begun = has_begun(facts, entry);
    item.is_ended = change_is_ended(facts, entry, record->channel);
    item.number = posting_facts_typed_number(facts, record->subject);
    item.is_typed = item.number.len > 0u ? 1u : 0u;
    item.is_withdrawn = posting_facts_tells_withdrawal(facts, record) ? 1u : 0u;
    item.is_apart = item.is_withdrawn != 0 && is_for_a_new_post(facts, entry) ? 1u : 0u;
    note_rights(&item, facts, record);
    return item;
}

static void put_live_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const live_words_case item = posting_facts_live_case(facts, record);
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", live_words_action(&item));
    posting_view_buf_part_id(buf, POSTING_PART_OTHER, " post_id=", record->post_id);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    live_words_do(buf, &item);
    posting_view_buf_mark_step(buf, live_words_mark(&item));
    if (item.is_typed != 0 && item.can_edit != 0 && item.reason == POSTING_ALERT_REASON_EVENT) posting_facts_put_right_event(buf, facts, record);
}

static bool halted_deletion(const posting_view_facts *facts, const posting_alert_record *record) {
    uint32_t count = publications_count(facts->pubs);
    if (record->kind != POSTING_ALERT_CHANNEL_HALTED || facts->follow == NULL) return false;
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *pub = publications_at(facts->pubs, index);
        if (pub == NULL || pub->channel != record->channel || memcmp(pub->post_id, record->post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (pub_follow_deletion_waits(facts->follow, pub->pub_id, pub->channel)) return true;
    }
    return false;
}

static void put_halted_bot(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const bool is_test = posting_route_account_of(&facts->content->places, record->channel) == EDITORIAL_ACCOUNT_TEST;
    posting_view_buf_cstr(buf, posting_halt_bot(record->reason, is_test));
}

bool posting_facts_is_double(const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *old = publications_by_id(facts->pubs, record->subject);
    return old != NULL && pub_follow_newer_is_out(facts->follow, facts->pubs, old);
}

core_str_t posting_facts_typed_number(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *record = facts->pubs == NULL ? NULL : publications_by_id(facts->pubs, pub_id);
    return record == NULL ? (core_str_t){NULL, 0} : pub_follow_typed_number_of(facts->pubs, record);
}

pub_follow_next posting_facts_next_change(const posting_view_facts *facts, const posts_entry *entry) {
    const pub_follow_facts asked = {.follow = facts->follow, .pubs = facts->pubs, .content = facts->content};
    if (facts->follow == NULL || facts->pubs == NULL) return (pub_follow_next){0};
    return pub_follow_next_change(&asked, entry->post_id, entry->channel);
}

static bool is_left_typed(const posting_view_facts *facts, const posting_alert_record *record) {
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || record->reason >= POSTING_ALERT_REASON_DELETE_REFUSED) return false;
    return posting_facts_typed_number(facts, record->subject).len > 0u;
}

static bool can_go_out_beside(const posting_view_facts *facts, const posts_entry *entry) {
    posting_content_approval found;
    if (entry == NULL || !posting_content_approval_of(facts->content, entry->post_id, &found)) return true;
    if (found.event_why == POSTING_APPROVAL_EVENT_CANCELLED || found.event_why == POSTING_APPROVAL_EVENT_GONE) return false;
    return posting_lines_text_is_kept(entry->state) || found.earlier_why != POSTING_APPROVAL_OLD_CAME;
}

static bool is_beside_a_new_post(const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *old = facts->pubs == NULL ? NULL : publications_by_id(facts->pubs, record->subject);
    const posts_entry *entry;
    if (old == NULL) return false;
    if (pub_follow_newer_is_out(facts->follow, facts->pubs, old)) return true;
    entry = posts_find(facts->posts, old->post_id);
    return posts_wish_beside(entry, old->revision) == POSTS_WISH_NEWER && can_go_out_beside(facts, entry);
}

bool posting_facts_left_online(const posting_view_facts *facts, const posting_alert_record *record) {
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || facts->follow == NULL || facts->pubs == NULL) return false;
    if (posting_facts_text_is_dropped(facts, record)) return false;
    if (pub_follow_left_online(facts->follow, facts->pubs, record->subject) != NULL) return true;
    return pub_follow_left_withdrawn(facts->follow, facts->pubs, record->subject) != NULL && is_beside_a_new_post(facts, record);
}

static void put_left_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *old = publications_by_id(facts->pubs, record->subject);
    posting_answer_lines_put_left_reason(buf, posting_facts_is_double(facts, record),
                                         publications_remote_id(facts->pubs, old));
}

static void put_step(posting_view_buf *buf, const lost_words_step *step, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    lost_words_put_action(buf, step, post_id);
    posting_lines_put_todo(buf, step->typed_number, step->todo);
    posting_view_buf_mark_step(buf, step->action);
}

static bool put_gone_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const lost_words_step step = posting_facts_gone_step(facts, record);
    if (step.action == NULL) return false;
    put_step(buf, &step, record->post_id);
    return true;
}

static void put_left_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const live_words_case item = posting_facts_live_case(facts, record);
    if (put_gone_action(buf, facts, record) || posting_facts_put_nowhere_change(buf, facts, record)) return;
    if (posting_facts_is_double(facts, record)) {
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

static bool is_refused_change(const posting_alert_record *record) {
    return record->kind == POSTING_ALERT_PUB_ATTENTION && record->reason == POSTING_ALERT_REASON_CHANGE_REFUSED;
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
    posting_view_buf_cstr(buf, "still online: Simple has deleted nothing, delete it there by hand");
    return true;
}

static bool put_not_asked(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (is_refused_change(record)) return posting_facts_put_not_changed(buf, facts, record);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || record->reason != POSTING_ALERT_REASON_CANNOT_DELETE) return false;
    return put_not_deleted(buf, facts, record);
}

static bool put_typed_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (posting_facts_typed_number(facts, record->subject).len == 0u) return put_not_asked(buf, facts, record);
    if (is_refused_change(record)) live_words_typed_change(buf);
    else if (is_left_typed(facts, record)) live_words_typed_left(buf);
    else if (record->kind == POSTING_ALERT_POST_GONE) live_words_typed_not_found(buf);
    else return false;
    return true;
}

static bool was_refused(const posting_view_facts *facts, const posting_alert_record *record) {
    return pub_follow_deletion_refused(facts->follow, record->subject, record->channel) && posting_facts_has_to_go(facts, record);
}

static posting_alert_record told_first(const posting_view_facts *facts, const posting_alert_record *record) {
    posting_alert_record told = *record;
    const bool is_news = told.reason == POSTING_ALERT_REASON_EVENT || told.reason == POSTING_ALERT_REASON_EVENT_HIDDEN ||
                         told.reason == POSTING_ALERT_REASON_ADDRESS;
    if (is_news && was_refused(facts, record)) told.reason = POSTING_ALERT_REASON_DELETE_REFUSED;
    else if (posting_facts_text_is_dropped(facts, record)) {
        told.reason = posting_facts_event_is_hidden(facts, record->post_id) ? POSTING_ALERT_REASON_EVENT_HIDDEN : POSTING_ALERT_REASON_EVENT;
    }
    else if (is_news && !is_beside_a_new_post(facts, record) && posting_facts_tells_withdrawal(facts, record)) told.reason = EDITORIAL_FOLLOW_ALERT_PERSON;
    return told;
}

static void put_week_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const week_watch_state *week = facts->alerts == NULL ? NULL : &facts->alerts->week;
    const week_words_ask ask = {.post_id = record->post_id, .now_utc = facts->now_utc, .lead = ""};
    if (record->reason == POSTING_ALERT_REASON_WEEK_LEFT_OUT) week_words_put_left_out(buf, week);
    else (void)week_words_put(buf, week, &ask);
}

static bool put_short_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (posting_facts_put_stand_reason(buf, facts, record)) return true;
    if (record->kind == POSTING_ALERT_POST_FAILED || posting_facts_left_online(facts, record)) return false;
    return put_typed_reason(buf, facts, record) || posting_facts_put_answer_reason(buf, facts, record);
}

static bool tells_a_changed_event(const posting_alert_record *record) {
    return live_words_covers(record->kind, record->reason) && record->reason == POSTING_ALERT_REASON_EVENT;
}

void posting_view_put_alert_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *shown) {
    const posting_alert_record told = told_first(facts, shown);
    const posting_alert_record *record = &told;
    if (record->kind == POSTING_ALERT_WEEK_CHANGED) put_week_reason(buf, facts, record);
    else if (record->kind == POSTING_ALERT_APPROVAL_LOST) put_why(buf, facts, record);
    else if (put_short_reason(buf, facts, record)) return;
    else if (record->kind == POSTING_ALERT_POST_FAILED) put_failed(buf, facts, record);
    else if (posting_facts_left_online(facts, record)) put_left_reason(buf, facts, record);
    else if (tells_a_changed_event(record)) put_event_changed(buf, facts, record);
    else posting_facts_put_why_missed(buf, facts, record);
    if (halted_deletion(facts, record)) posting_view_buf_cstr(buf, "; the message of this post is still online, its deletion waits");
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

static bool is_about_a_message(const posting_alert_record *record) {
    return record->kind == POSTING_ALERT_UNKNOWN_GAVE_UP || record->kind == POSTING_ALERT_PUB_ATTENTION;
}

static lost_words_step first_step(const posting_view_facts *facts, const posting_alert_record *record) {
    lost_words_step step = {0};
    if (is_about_a_message(record)) step = posting_facts_deletion_step(facts, record);
    if (step.action != NULL || !posting_alerts_leads_to_text(record->kind, record->reason)) return step;
    step = lost_words_settle(facts->content, record->post_id);
    if (step.action != NULL) return step;
    step.pub_id = posting_facts_lost_change(facts, record->post_id);
    if (step.pub_id == NULL) return step;
    step.action = "resolve";
    step.todo = "look whether the new text is online and call resolve; after that, change the post only if its text is still wrong";
    return step;
}

static void lost_put_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record, const lost_words_step *step) {
    if (posting_facts_put_settle_first(buf, facts, record, step->pub_id)) return;
    put_step(buf, step, record->post_id);
}

static bool put_known_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const lost_words_step first = is_refused_change(record) ? (lost_words_step){0} : first_step(facts, record);
    if (first.action == NULL) return false;
    if (record->kind == POSTING_ALERT_PUB_ATTENTION && record->reason >= POSTING_ALERT_REASON_CHANGE_REFUSED) put_step(buf, &first, record->post_id);
    else lost_put_step(buf, facts, record, &first);
    return true;
}

static bool put_waiting_deletion(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (!halted_deletion(facts, record)) return false;
    posting_alerts_put_halted_deletion(buf, record);
    put_halted_bot(buf, facts, record);
    posting_view_buf_mark_action(buf, posting_alerts_action(record->kind, record->reason, posting_alerts_has_post(record)).name);
    return true;
}

static bool put_message_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    return is_about_a_message(record) && !is_refused_change(record) && put_gone_action(buf, facts, record);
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
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "none");
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=", no_step);
    posting_view_buf_mark_step(buf, "none");
    return true;
}

static bool has_live_words(const posting_view_facts *facts, const posting_alert_record *record) {
    if (!posting_alerts_has_post(record)) return false;
    return is_left_typed(facts, record) || live_words_covers(record->kind, record->reason);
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

static bool is_waiting_draft(const posting_alert_record *record, const posts_entry *entry) {
    return record->kind == POSTING_ALERT_DRAFT_WAIT && entry->state == EDITORIAL_POST_DRAFT;
}

static bool is_about_a_text(const posting_alert_record *record, const posts_entry *entry) {
    if (record->kind == POSTING_ALERT_POST_FAILED || record->kind == POSTING_ALERT_POST_MISSED) return true;
    return record->kind == POSTING_ALERT_APPROVAL_LOST || is_waiting_draft(record, entry);
}

static lost_words_step text_step(const posting_view_facts *facts, const posting_alert_record *record, const posts_entry *entry) {
    lost_words_step step = {0};
    if (!is_about_a_text(record, entry)) return step;
    step = posting_facts_first(facts, entry);
    if (step.action == NULL && record->kind == POSTING_ALERT_POST_FAILED) step = posting_facts_hand_step(facts, entry);
    if (step.action == NULL) step = posting_facts_held_step(facts, entry);
    if (step.action != NULL || record->kind == POSTING_ALERT_POST_MISSED) return step;
    if (record->kind == POSTING_ALERT_POST_FAILED) return failed_words_next(facts->content, entry->post_id, entry->state);
    step = lost_words_next(facts->content, entry->post_id, entry->state);
    return is_waiting_draft(record, entry) && strcmp(step.action, "approve") == 0 ? (lost_words_step){0} : step;
}

lost_words_step posting_facts_missed_step(const posting_view_facts *facts, const posts_entry *entry) {
    lost_words_step step = posting_facts_first(facts, entry);
    if (step.action != NULL && posting_facts_settle_shows(facts, step.pub_id)) step.action = "show";
    if (step.action == NULL) step = posting_facts_held_step(facts, entry);
    if (step.action != NULL) return step;
    return (lost_words_step){.action = "schedule", .todo = posting_alerts_advice(POSTING_ALERT_POST_MISSED)};
}

static bool put_missed_action(posting_view_buf *buf, const posting_alert_record *record) {
    if (!posting_answer_lines_put_missed_action(buf, record)) return false;
    posting_view_buf_mark_step(buf, "schedule");
    return true;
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
    if (put_missed_action(buf, record)) return;
    posting_alerts_put_action(buf, record);
    posting_view_buf_mark_action(buf, posting_alerts_action(record->kind, record->reason, posting_alerts_has_post(record)).name);
    if (record->kind == POSTING_ALERT_CHANNEL_HALTED) put_halted_bot(buf, facts, record);
}

void posting_view_put_lost_plan(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *record = facts->alerts == NULL ? NULL : posting_alerts_lost_of(facts->alerts, entry->post_id);
    bool lost = record != NULL;
    if (!lost && facts->alerts != NULL) record = posting_alerts_failed_of(facts->alerts, entry->post_id);
    if (record == NULL || (lost && posting_facts_is_being_sent(facts, entry))) return;
    posting_view_buf_part(buf, POSTING_PART_OTHER, lost ? "plan lost" : "not sent");
    (void)posting_names_append_time(buf, facts, record->due_utc, ", it was planned for ");
    posting_view_buf_cstr(buf, ": ");
    posting_view_put_alert_reason(buf, facts, record);
    if (!lost && posting_rows_no_step(facts, record) == NULL) {
        const lost_words_step step = text_step(facts, record, entry);
        posting_lines_put_row_end(buf);
        posting_view_buf_part_cstr(buf, POSTING_PART_DO, "do: ", step.todo);
        posting_view_buf_mark_step(buf, step.action);
    }
    posting_lines_put_row_end(buf);
}

void posting_view_put_refused(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *record = facts->alerts == NULL ? NULL : posting_alerts_refused_of(facts->alerts, entry->post_id);
    if (record == NULL) return;
    posting_view_buf_part(buf, POSTING_PART_OTHER, "refused: ");
    posting_view_put_alert_reason(buf, facts, record);
    posting_view_put_alert_action(buf, facts, record);
    posting_lines_put_row_end(buf);
}
