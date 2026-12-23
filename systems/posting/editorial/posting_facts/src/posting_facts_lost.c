#include <string.h>

#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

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

static const uint8_t *lost_change_of(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t count = publications_count(facts->pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(facts->pubs, index);
        if (record == NULL || record->due_utc != 0 || !publications_unclear(record)) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0) return record->pub_id;
    }
    return NULL;
}

static void put_event_changed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const posting_content_event *event = entry == NULL ? NULL : posting_lines_event(facts->content, entry->event_id);
    posting_alerts_put_reason(buf, record);
    if (event != NULL && event->has_core != 0 && record->due_utc > 0 && event->start_utc != record->due_utc) {
        (void)posting_names_append_time(buf, facts, record->due_utc, ": its start, from ");
        (void)posting_names_append_time(buf, facts, event->start_utc, " to ");
    }
    posting_view_buf_cstr(buf, lost_change_of(facts, record->post_id) == NULL
                                   ? "; the old text is still online" : "; it is not known whether the new text is online");
}

static live_words_case live_case_of(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const posting_content_channel *channel = NULL;
    live_words_case item = {.reason = record->reason, .post_state = entry != NULL ? entry->state : 0u};
    if (record->channel >= 1u && record->channel <= POSTING_CONTENT_CHANNELS_CAP) channel = &facts->content->channels[record->channel - 1u];
    if (channel == NULL || channel->has_desc == 0 || channel->desc.mode != EDITORIAL_MODE_API) return item;
    item.can_edit = (channel->desc.flags & EDITORIAL_CHAN_CAN_EDIT) != 0 ? 1u : 0u;
    item.can_delete = (channel->desc.flags & EDITORIAL_CHAN_CAN_DELETE) != 0 ? 1u : 0u;
    return item;
}

static void put_live_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const live_words_case item = live_case_of(facts, record);
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, live_words_action(&item));
    posting_view_buf_id(buf, " post_id=", record->post_id);
    posting_view_buf_cstr(buf, " do=");
    live_words_do(buf, &item);
}

void posting_view_put_alert_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    if (record->kind == POSTING_ALERT_APPROVAL_LOST) put_why(buf, facts, record);
    else if (record->kind == POSTING_ALERT_POST_FAILED) put_failed(buf, facts, record);
    else if (live_words_covers(record->kind, record->reason) && record->reason == POSTING_ALERT_REASON_EVENT) put_event_changed(buf, facts, record);
    else posting_alerts_put_reason(buf, record);
}

static bool put_picture_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    static const posting_view_labels labels = {" do=", "; ", "", false};
    const posts_entry *entry = record->kind == POSTING_ALERT_DRAFT_WAIT ? posts_find(facts->posts, record->post_id) : NULL;
    if (entry == NULL || !posting_view_lacks_picture(facts, entry)) return false;
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, posting_facts_next(facts, entry).action);
    posting_view_buf_id(buf, " post_id=", record->post_id);
    posting_view_put_need(buf, facts, entry, &labels);
    return true;
}

static const lost_words_step WITHDRAW_AGAIN = {
    .action = "withdraw", .todo = "look at the channel: if the old message is still there, delete it by hand, then call withdraw;"
                                    " after that, a new text can be written with edit"};

static bool text_is_kept(uint8_t post_state) {
    return post_state == EDITORIAL_POST_APPROVED_STATE || post_state == EDITORIAL_POST_SCHEDULED_STATE;
}

static lost_words_step deletion_step(const posting_view_facts *facts, const posting_alert_record *record) {
    static const lost_words_step newer = {.action = "show", .todo = "look at the channel: if the old message is still there, delete it by hand;"
                                                                    " do not call withdraw, it takes down the new text"};
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    if (!pub_follow_deletion_lost(facts->follow, record->subject, record->channel) || entry == NULL) return (lost_words_step){0};
    if (text_is_kept(entry->state) || pub_follow_open_loss(facts->follow, facts->pubs, entry->post_id) == NULL) return newer;
    return WITHDRAW_AGAIN;
}

lost_words_step posting_facts_first(const posting_view_facts *facts, const posts_entry *entry) {
    if (entry->state == EDITORIAL_POST_STALE_STATE && facts->follow != NULL && facts->pubs != NULL &&
        pub_follow_open_loss(facts->follow, facts->pubs, entry->post_id) != NULL) return WITHDRAW_AGAIN;
    return lost_words_settle(facts->content, entry->post_id);
}

static lost_words_step first_step(const posting_view_facts *facts, const posting_alert_record *record) {
    lost_words_step step = {0};
    if (record->kind == POSTING_ALERT_UNKNOWN_GAVE_UP || record->kind == POSTING_ALERT_PUB_ATTENTION) step = deletion_step(facts, record);
    if (step.action != NULL || !posting_alerts_leads_to_text(record->kind, record->reason)) return step;
    step = lost_words_settle(facts->content, record->post_id);
    if (step.action != NULL) return step;
    step.pub_id = lost_change_of(facts, record->post_id);
    if (step.pub_id == NULL) return step;
    step.action = "resolve";
    step.todo = "look whether the new text is online and call resolve; after that, change the post only if its text is still wrong";
    return step;
}

static void lost_put_step(posting_view_buf *buf, const lost_words_step *step, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    lost_words_put_action(buf, step, post_id);
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, step->todo);
}

static bool put_own_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const char *no_step = posting_rows_no_step(facts, record);
    if (no_step != NULL) {
        posting_view_put_no_step(buf, " action=none do=", no_step, "");
        return true;
    }
    const lost_words_step first = first_step(facts, record);
    if (first.action != NULL) {
        lost_put_step(buf, &first, record->post_id);
        return true;
    }
    if (!live_words_covers(record->kind, record->reason) || !posting_alerts_has_post(record)) return false;
    put_live_action(buf, facts, record);
    return true;
}

void posting_view_put_alert_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    bool failed = record->kind == POSTING_ALERT_POST_FAILED;
    lost_words_step step;
    if (put_own_action(buf, facts, record) || put_picture_step(buf, facts, record)) return;
    if ((record->kind != POSTING_ALERT_APPROVAL_LOST && !failed) || entry == NULL) {
        posting_alerts_put_action(buf, record);
        return;
    }
    step = posting_facts_first(facts, entry);
    if (step.action == NULL) step = failed ? failed_words_next(facts->content, entry->post_id, entry->state)
                                           : lost_words_next(facts->content, entry->post_id, entry->state);
    lost_put_step(buf, &step, record->post_id);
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
