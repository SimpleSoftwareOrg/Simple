#include <string.h>

#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/sent_place/sent_place.h"
#include "systems/posting/editorial/sent_words/sent_words.h"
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

static void put_right_event(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    sent_words_event event;
    sent_words_read(facts->content, record->subject, &event);
    sent_words_put_event(buf, &event, "; corrected, the post is for ");
}

static live_words_case live_case_of(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    live_words_case item = {.reason = record->reason, .post_state = entry != NULL ? entry->state : 0u};
    item.is_kept = entry != NULL && posting_view_is_kept(facts, entry) ? 1u : 0u;
    item.is_begun = has_begun(facts, entry);
    item.is_ended = change_is_ended(facts, entry, record->channel);
    item.number = posting_facts_typed_number(facts, record->subject);
    item.is_typed = item.number.len > 0u ? 1u : 0u;
    note_rights(&item, facts, record);
    return item;
}

static void put_live_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const live_words_case item = live_case_of(facts, record);
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, live_words_action(&item));
    posting_view_buf_id(buf, " post_id=", record->post_id);
    posting_view_buf_cstr(buf, " do=");
    live_words_do(buf, &item);
    if (item.is_typed != 0 && item.can_edit != 0 && item.reason == POSTING_ALERT_REASON_EVENT) put_right_event(buf, facts, record);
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
    pub_follow_next next = {0};
    if (facts->follow == NULL || facts->pubs == NULL) return next;
    next = pub_follow_next_change(&asked, entry->post_id, entry->channel);
    next.is_withdrawn = posting_facts_withdrawal_stands(facts, entry->post_id) ? 1u : 0u;
    next.withdrawn_for = posting_facts_withdrawn_for(facts, entry->post_id);
    return next;
}

static bool is_left_typed(const posting_view_facts *facts, const posting_alert_record *record) {
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || record->reason >= POSTING_ALERT_REASON_DELETE_REFUSED) return false;
    return posting_facts_typed_number(facts, record->subject).len > 0u;
}

bool posting_facts_left_online(const posting_view_facts *facts, const posting_alert_record *record) {
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || facts->follow == NULL || facts->pubs == NULL) return false;
    return pub_follow_left_online(facts->follow, facts->pubs, record->subject) != NULL;
}

static void put_left_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *old = publications_by_id(facts->pubs, record->subject);
    core_str_t number = message_number_shown(publications_remote_id(facts->pubs, old));
    posting_view_buf_cstr(buf, live_words_left(posting_facts_is_double(facts, record)));
    posting_view_buf_cstr(buf, " old_message=");
    posting_view_buf_plain(buf, number.ptr, number.len);
}

static bool counts_as_online(const posting_view_facts *facts, const publications_record *record, const posts_entry *entry) {
    const pub_follow_left left = {.facts = {.follow = facts->follow, .pubs = facts->pubs, .content = facts->content},
                                  .entry = entry, .record = record};
    posting_content_approval found;
    if (record == NULL || !pub_follow_left_by_word(&left)) return false;
    if (entry->state == EDITORIAL_POST_WITHDRAWN_STATE || pub_follow_withdrawal_stands(facts->follow, record->pub_id, record->channel)) return true;
    return posting_content_approval_of(facts->content, entry->post_id, &found) && found.older_live >= POSTING_CONTENT_LIVE_KEPT &&
           found.edits_live == 0;
}

static bool text_is_kept(uint8_t post_state) {
    return post_state == EDITORIAL_POST_APPROVED_STATE || post_state == EDITORIAL_POST_SCHEDULED_STATE;
}

static const char *gone_todo(const posting_view_facts *facts, const publications_record *left, const posts_entry *entry) {
    static const char *const TODO[2][2] = {
        {"delete it there by hand, then call resolve with outcome not_online; until then it counts as online",
         "delete the old message there by hand, then call resolve with outcome not_online; do not call withdraw, it takes down the new text"},
        {"look at the channel: if the old message is still there, delete it by hand; then call resolve with outcome not_online; until then it"
         " counts as online",
         "look at the channel: if the old message is still there, delete it by hand; then call resolve with outcome not_online; do not call"
         " withdraw, it takes down the new text"}};
    const bool is_beside = text_is_kept(entry->state) || pub_follow_newer_is_out(facts->follow, facts->pubs, left);
    return TODO[pub_follow_deletion_lost(facts->follow, left->pub_id, left->channel) ? 1 : 0][is_beside ? 1 : 0];
}

static lost_words_step gone_step(const posting_view_facts *facts, const publications_record *left, const posts_entry *entry) {
    return (lost_words_step){.action = "resolve", .pub_id = left->pub_id, .typed_number = posting_facts_typed_number(facts, left->pub_id),
                             .todo = gone_todo(facts, left, entry)};
}

static void put_step(posting_view_buf *buf, const lost_words_step *step, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    lost_words_put_action(buf, step, post_id);
    posting_view_buf_cstr(buf, " do=");
    if (step->typed_number.len > 0u) posting_view_put_look_first(buf, step->typed_number, POSTING_LINES_LOOK_STEP);
    posting_view_buf_cstr(buf, step->todo);
}

static bool put_gone_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const publications_record *left = publications_by_id(facts->pubs, record->subject);
    lost_words_step step;
    if (entry == NULL || !counts_as_online(facts, left, entry)) return false;
    step = gone_step(facts, left, entry);
    put_step(buf, &step, record->post_id);
    return true;
}

static void put_left_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const live_words_case item = live_case_of(facts, record);
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    if (put_gone_action(buf, facts, record)) return;
    if (entry != NULL && posting_facts_put_nowhere_change(buf, facts, entry, &item)) return;
    if (posting_facts_is_double(facts, record)) {
        posting_view_buf_id(buf, " action=resolve pub_id=", record->subject);
        posting_view_buf_cstr(buf, " do=");
        live_words_typed_step(buf, &item, "delete the old post there by hand, then call resolve with outcome not_online");
        return;
    }
    posting_view_buf_cstr(buf, item.can_edit != 0 || item.is_begun != 0 ? " action=show" : " action=withdraw");
    posting_view_buf_id(buf, " post_id=", record->post_id);
    posting_view_buf_cstr(buf, " do=");
    live_words_left_do(buf, &item);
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
    posting_view_buf_cstr(buf, "; Simple looked ");
    posting_view_buf_u64(buf, record->total);
    posting_view_buf_cstr(buf, record->total == 1u ? " time" : " times");
    (void)posting_names_append_time(buf, facts, posting_view_utc(record->last_us), ", last at ");
    posting_view_buf_cstr(buf, ", and could not settle it");
}

static bool put_typed_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (posting_facts_typed_number(facts, record->subject).len == 0u) return false;
    if (is_refused_change(record)) live_words_typed_change(buf);
    else if (is_left_typed(facts, record)) live_words_typed_left(buf);
    else if (record->kind == POSTING_ALERT_POST_GONE) live_words_typed_not_found(buf);
    else return false;
    return true;
}

static posting_alert_record told_first(const posting_view_facts *facts, const posting_alert_record *record) {
    posting_alert_record told = *record;
    const bool is_news = told.reason == POSTING_ALERT_REASON_EVENT || told.reason == POSTING_ALERT_REASON_EVENT_HIDDEN ||
                         told.reason == POSTING_ALERT_REASON_ADDRESS;
    if (is_news && posting_facts_tells_withdrawal(facts, record)) told.reason = EDITORIAL_FOLLOW_ALERT_PERSON;
    return told;
}

void posting_view_put_alert_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *shown) {
    const posting_alert_record told = told_first(facts, shown);
    const posting_alert_record *record = &told;
    if (record->kind == POSTING_ALERT_APPROVAL_LOST) put_why(buf, facts, record);
    else if (record->kind == POSTING_ALERT_POST_FAILED) put_failed(buf, facts, record);
    else if (posting_facts_left_online(facts, record)) put_left_reason(buf, facts, record);
    else if (put_typed_reason(buf, facts, record)) return;
    else if (posting_facts_put_answer_reason(buf, facts, record)) return;
    else if (live_words_covers(record->kind, record->reason) && record->reason == POSTING_ALERT_REASON_EVENT) put_event_changed(buf, facts, record);
    else posting_facts_put_why_missed(buf, facts, record);
    if (halted_deletion(facts, record)) posting_view_buf_cstr(buf, "; the message of this post is still online, its deletion waits");
    put_looks(buf, facts, record);
}

static bool put_picture_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    static const posting_view_labels labels = {" do=", "; ", "", false};
    const posts_entry *entry = record->kind == POSTING_ALERT_DRAFT_WAIT ? posts_find(facts->posts, record->post_id) : NULL;
    if (entry == NULL || !posting_view_lacks_part(facts, entry)) return false;
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, posting_facts_next(facts, entry).action);
    posting_view_buf_id(buf, " post_id=", record->post_id);
    posting_view_put_need(buf, facts, entry, &labels);
    return true;
}

static bool waits_for_the_deletion(const posting_view_facts *facts, const publications_record *record, const posts_entry *entry) {
    return text_is_kept(entry->state) && pub_follow_deletion_waits(facts->follow, record->pub_id, record->channel);
}

static lost_words_step step_on_its_way(const posting_view_facts *facts, const posts_entry *entry) {
    static const lost_words_step WAITS = {
        .action = "show", .todo = "nothing, the old post may still go out and is deleted first; after that the new text can be planned"};
    posting_content_approval found;
    if (!text_is_kept(entry->state) || !posting_content_approval_of(facts->content, entry->post_id, &found)) return (lost_words_step){0};
    return found.older_live == POSTING_CONTENT_LIVE_LEAVING ? WAITS : (lost_words_step){0};
}

static bool may_change_what_came(const posting_view_facts *facts, const posts_entry *entry) {
    posting_content_approval found;
    if (!posting_content_approval_of(facts->content, entry->post_id, &found)) return false;
    return found.approve_again != 0 && found.lost_why == POSTING_APPROVAL_OLD_CAME;
}

static lost_words_step kept_step(const posting_view_facts *facts, const posts_entry *entry) {
    static const lost_words_step WAITS = {.action = "show", .todo = "nothing, the old message is deleted first; after that the new text can be planned"};
    lost_words_step step = step_on_its_way(facts, entry);
    uint32_t count = facts->follow == NULL ? 0u : publications_count(facts->pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(facts->pubs, index);
        if (!pub_follow_left_of_post(record, entry)) continue;
        if (counts_as_online(facts, record, entry)) return may_change_what_came(facts, entry) ? step : gone_step(facts, record, entry);
        if (!waits_for_the_deletion(facts, record, entry)) continue;
        step = posting_facts_deletion_needs_person(facts, record) ? gone_step(facts, record, entry) : WAITS;
    }
    return step;
}

static lost_words_step deletion_step(const posting_view_facts *facts, const posting_alert_record *record) {
    static const lost_words_step IS_ASKED = {.action = "show", .todo = "nothing, the channel is asked once more to delete it"};
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const publications_record *left = publications_by_id(facts->pubs, record->subject);
    if (entry == NULL || left == NULL || facts->follow == NULL) return (lost_words_step){0};
    if (posting_facts_deletion_needs_person(facts, left)) return gone_step(facts, left, entry);
    if (pub_follow_deletion_waits(facts->follow, record->subject, record->channel)) return IS_ASKED;
    if (pub_follow_deletion_refused(facts->follow, record->subject, record->channel) ||
        pub_follow_deletion_lost(facts->follow, record->subject, record->channel)) return gone_step(facts, left, entry);
    return (lost_words_step){0};
}

lost_words_step posting_facts_first(const posting_view_facts *facts, const posts_entry *entry) {
    const lost_words_step kept = kept_step(facts, entry);
    if (kept.action != NULL) return kept;
    return lost_words_settle(facts->content, entry->post_id);
}

static const char *refused_change_todo(const posting_view_facts *facts, const posting_alert_record *record, const posts_entry *entry) {
    static const char *const TODO[2][2] = {
        {"correct the text there by hand, then call resolve with outcome \"online\"; or delete it there by hand, call withdraw and do what its"
         " answer says",
         "correct the text there by hand, then call resolve with outcome \"online\"; or delete it there by hand, call withdraw and do what its"
         " answer says, then edit, approve and schedule it: it goes out as a new post"},
        {"correct the text there by hand, then call resolve with outcome \"online\"; or call withdraw to take it down",
         "correct the text there by hand, then call resolve with outcome \"online\"; or call withdraw to take it down, then edit,"
         " approve and schedule it: it goes out as a new post"}};
    return TODO[live_case_of(facts, record).can_delete != 0 ? 1 : 0][posting_rows_ahead(facts, entry) ? 1 : 0];
}

static lost_words_step refused_change_step(const posting_view_facts *facts, const posting_alert_record *record, uint8_t *pub_id) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    lost_words_step step = {0};
    if (entry == NULL || facts->follow == NULL || !text_is_kept(entry->state)) return step;
    if (!publications_key(entry->post_id, entry->revision, record->channel, pub_id)) return step;
    if (!pub_follow_change_refused(facts->follow, pub_id, record->channel)) return step;
    return (lost_words_step){.action = "resolve", .todo = refused_change_todo(facts, record, entry), .pub_id = pub_id};
}

static bool is_about_a_message(const posting_alert_record *record) {
    return record->kind == POSTING_ALERT_UNKNOWN_GAVE_UP || record->kind == POSTING_ALERT_PUB_ATTENTION;
}

static lost_words_step first_step(const posting_view_facts *facts, const posting_alert_record *record) {
    lost_words_step step = {0};
    if (is_about_a_message(record)) step = deletion_step(facts, record);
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

static void put_hand_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record, const lost_words_step *step) {
    const live_words_case item = live_case_of(facts, record);
    lost_words_put_action(buf, step, record->post_id);
    posting_view_buf_cstr(buf, " do=");
    live_words_typed_step(buf, &item, step->todo);
    if (item.is_typed == 0 || !is_refused_change(record)) return;
    posting_view_buf_cstr(buf, "; if this post has another number, give resolve that number as message");
    put_right_event(buf, facts, record);
}

static bool put_known_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    const lost_words_step first = is_refused_change(record) ? refused_change_step(facts, record, pub_id) : first_step(facts, record);
    if (first.action == NULL) return false;
    if (record->kind == POSTING_ALERT_PUB_ATTENTION && record->reason >= POSTING_ALERT_REASON_CHANGE_REFUSED) put_hand_step(buf, facts, record, &first);
    else lost_put_step(buf, facts, record, &first);
    return true;
}

static bool put_waiting_deletion(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (!halted_deletion(facts, record)) return false;
    posting_alerts_put_halted_deletion(buf, record);
    put_halted_bot(buf, facts, record);
    return true;
}

static bool put_message_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    return is_about_a_message(record) && !is_refused_change(record) && put_gone_action(buf, facts, record);
}

static bool put_own_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const char *no_step = posting_rows_no_step(facts, record);
    if (no_step != NULL) {
        posting_view_put_no_step(buf, " action=none do=", no_step, "");
        return true;
    }
    if (posting_facts_left_online(facts, record)) {
        put_left_action(buf, facts, record);
        return true;
    }
    if (posting_facts_put_answer_step(buf, facts, record)) return true;
    if (put_message_action(buf, facts, record)) return true;
    if (put_known_step(buf, facts, record)) return true;
    if (put_waiting_deletion(buf, facts, record)) return true;
    if ((!is_left_typed(facts, record) && !live_words_covers(record->kind, record->reason)) || !posting_alerts_has_post(record)) return false;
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
    const bool is_draft = record->kind == POSTING_ALERT_DRAFT_WAIT && entry->state == EDITORIAL_POST_DRAFT;
    const bool failed = record->kind == POSTING_ALERT_POST_FAILED;
    lost_words_step step = {0};
    if (!is_draft && !failed && record->kind != POSTING_ALERT_APPROVAL_LOST) return step;
    step = posting_facts_first(facts, entry);
    if (step.action != NULL) return step;
    if (failed) return failed_words_next(facts->content, entry->post_id, entry->state);
    step = lost_words_next(facts->content, entry->post_id, entry->state);
    return is_draft && strcmp(step.action, "approve") == 0 ? (lost_words_step){0} : step;
}

void posting_view_put_alert_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *shown) {
    const posting_alert_record told = told_first(facts, shown);
    const posting_alert_record *record = &told;
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    lost_words_step step = {0};
    if (put_own_action(buf, facts, record) || put_picture_step(buf, facts, record) || put_begun_step(buf, facts, record)) return;
    if (entry != NULL) step = text_step(facts, record, entry);
    if (step.action != NULL) {
        lost_put_step(buf, facts, record, &step);
        return;
    }
    posting_alerts_put_action(buf, record);
    if (record->kind == POSTING_ALERT_CHANNEL_HALTED) put_halted_bot(buf, facts, record);
}

void posting_view_put_lost_plan(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *record = facts->alerts == NULL ? NULL : posting_alerts_lost_of(facts->alerts, entry->post_id);
    bool lost = record != NULL;
    if (!lost && facts->alerts != NULL) record = posting_alerts_failed_of(facts->alerts, entry->post_id);
    if (record == NULL) return;
    posting_view_buf_cstr(buf, lost ? "plan lost" : "not sent");
    (void)posting_names_append_time(buf, facts, record->due_utc, ", it was planned for ");
    posting_view_buf_cstr(buf, ": ");
    posting_view_put_alert_reason(buf, facts, record);
    if (!lost && posting_rows_no_step(facts, record) == NULL) {
        posting_view_buf_cstr(buf, "\ndo: ");
        posting_view_buf_cstr(buf, failed_words_next(facts->content, entry->post_id, entry->state).todo);
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_view_put_refused(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *record = facts->alerts == NULL ? NULL : posting_alerts_refused_of(facts->alerts, entry->post_id);
    if (record == NULL) return;
    posting_view_buf_cstr(buf, "refused: ");
    posting_view_put_alert_reason(buf, facts, record);
    posting_view_put_alert_action(buf, facts, record);
    posting_view_buf_raw(buf, "\n", 1u);
}
