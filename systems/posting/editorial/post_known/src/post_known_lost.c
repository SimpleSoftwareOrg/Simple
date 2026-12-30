#include <string.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_list.h"
#include "systems/posting/editorial/sent_place/sent_place.h"
#include "systems/posting/editorial/week_words/week_words.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static bool post_known_rule_check(const post_known_books *books, const posts_entry *entry, lost_words_rule *rule) {
    posting_content_approval found;
    if (books == NULL || books->rule_check == NULL || entry == NULL) return false;
    if (!books->rule_check(books->rule_context, entry, rule)) return false;
    rule->is_online = books->content != NULL && posting_content_approval_of(books->content, entry->post_id, &found) &&
                      posting_content_stays_online(&found) ? 1u : 0u;
    return true;
}

bool post_known_put_rule_why(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry) {
    lost_words_rule rule;
    return post_known_rule_check(books, entry, &rule) && lost_words_rule_why(buf, &rule);
}

void post_known_write_rule_why(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry) {
    lost_words_rule rule;
    if (!post_known_rule_check(books, entry, &rule)) return;
    lost_words_rule_write_why(buf, &rule);
}

bool post_known_put_rule_parts(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry) {
    lost_words_rule rule;
    return post_known_rule_check(books, entry, &rule) && lost_words_rule_parts(buf, &rule);
}

void post_known_rule_step(const post_known_books *books, const posts_entry *entry, lost_words_step *step) {
    lost_words_rule rule;
    if (entry == NULL || step == NULL || step->action == NULL) return;
    if (entry->state != EDITORIAL_POST_STALE_STATE || entry->reason != EDITORIAL_STALE_RULE_CHANGED) return;
    if (!core_str_same(step->action, "edit") && !posting_answer_lines_is_deny_do(core_str_from_cstr(step->todo))) return;
    if (!post_known_rule_check(books, entry, &rule)) return;
    if (lost_words_rule_todo_of(&rule, &step->todo)) step->sends = lost_words_rule_sends(&rule);
}

bool post_known_week_took_the_yes(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    if (books->content == NULL || books->alerts == NULL || !posting_content_approval_of(books->content, post_id, &found)) return false;
    if ((found.marks & POSTING_ROUTE_WEEK_CHANGED) == 0 || posting_content_stays_online(&found)) return false;
    return posting_alerts_is_open(books->alerts, POSTING_ALERT_APPROVAL_LOST, post_id);
}

static const lost_words_step YES_ENDS = {.action = "show", .sends = POSTING_SENDS,
                                         .todo = "it does not go out: its approval ends now, because an event that it follows changed;"
                                                 " look at this list again, then it says what to do"};

bool post_known_new_text_is_held(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_entry *entry = books->posts == NULL ? NULL : posts_find(books->posts, post_id);
    posting_content_approval found;
    if (entry == NULL || entry->state == EDITORIAL_POST_DRAFT || books->content == NULL) return false;
    if (!posting_content_approval_of(books->content, post_id, &found)) return false;
    if (entry->state == EDITORIAL_POST_STALE_STATE) return found.is_live == 0 && posting_content_stays_online(&found);
    return posting_content_new_text_is_held(&found);
}

const lost_words_step *post_known_held_step(const post_known_books *books, const posts_entry *entry) {
    static const lost_words_step HELD = {.action = "show", .sends = POSTING_SENDS,
                                         .todo = "the new text waits for a new yes: look at it with show; if it is right, approve it again;"
                                                 " if it is wrong, call edit, then approve"};
    if (!post_known_new_text_is_held(books, entry->post_id)) return NULL;
    return entry->state == EDITORIAL_POST_STALE_STATE ? &HELD : &YES_ENDS;
}

const lost_words_step *post_known_refused_yes(const post_known_books *books, const posts_entry *entry) {
    static const lost_words_step WRITE = {.action = "show", .sends = POSTING_SENDS,
                                          .todo = "it needs a new yes, but `approve` refuses its text now, and show says why: call edit, then approve"};
    static const lost_words_step LOOK = {.action = "show", .sends = POSTING_SENDS,
                                         .todo = "it needs a new yes, but `approve` refuses it now, and show says why"};
    return post_known_rule_refuses(books, entry) || post_known_is_too_long(books, entry) ? &WRITE : &LOOK;
}

const lost_words_step *post_known_week_step(const post_known_books *books, const posts_entry *entry) {
    static const lost_words_step READ = {.action = "show", .sends = POSTING_SENDS,
                                         .todo = "read the post: if its text is now wrong, call withdraw, then edit, approve and schedule;"
                                                 " if it is still right, leave it as it is"};
    static const lost_words_step AGAIN = {.action = "show", .sends = POSTING_SENDS,
                                          .todo = "it needs a new yes: look at it with show; if its text is still right, approve it again;"
                                                  " if it is now wrong, call edit, then approve; or withdraw it"};
    const bool is_waiting = entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
    posting_content_approval found;
    if (!is_waiting && entry->state != EDITORIAL_POST_STALE_STATE) return NULL;
    if (books->content != NULL && posting_content_approval_of(books->content, entry->post_id, &found) &&
        (found.marks & POSTING_ROUTE_WEEK_CHANGED) != 0) return is_waiting ? &YES_ENDS : &AGAIN;
    return is_waiting ? &READ : NULL;
}

static bool post_known_put_settled_week(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *lost) {
    const posts_entry *entry = posts_find(books->posts, lost->post_id);
    posting_content_approval found;
    if (entry == NULL || books->content == NULL || !posting_approval_has_no_event(entry->event_id)) return false;
    if (!posting_content_approval_of(books->content, lost->post_id, &found)) return false;
    if (found.earlier_why != POSTING_APPROVAL_SETUP_CHANGED || found.marks != 0) return false;
    posting_view_buf_cstr(buf, "after this post was approved, the channel's setup or an event that it follows was changed.");
    return true;
}

static void post_known_put_lost_week(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *lost) {
    const lost_words_plan plan = {.content = books->content, .post_id = lost->post_id, .stale_reason = lost->reason};
    const week_words_ask ask = {.post_id = lost->post_id, .now_utc = posting_event_times_now(&books->content->times), .lead = " "};
    lost_words_why(buf, &plan);
    week_words_write(buf, &books->alerts->week, &ask);
}

void post_known_put_why(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *lost) {
    const posting_plan *held;
    lost_words_plan plan;
    if (books == NULL || books->alerts == NULL || buf == NULL || lost == NULL) return;
    if (lost->reason == EDITORIAL_STALE_RULE_CHANGED &&
        post_known_put_rule_why(books, buf, posts_find(books->posts, lost->post_id))) {
        return;
    }
    if (post_known_week_took_the_yes(books, lost->post_id)) {
        post_known_put_lost_week(books, buf, lost);
        return;
    }
    if (post_known_put_settled_week(books, buf, lost)) return;
    held = posting_plans_lost(&books->alerts->plans, lost->post_id);
    plan = (lost_words_plan){.content = books->content, .post_id = lost->post_id, .stale_reason = lost->reason};
    if (held != NULL) plan.approved_start_utc = held->approved_start_utc;
    lost_words_why(buf, &plan);
}

const uint8_t *post_known_lost_change(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    if (books == NULL || books->pubs == NULL || post_id == NULL) return NULL;
    for (uint32_t index = publications_next_of(books->pubs, post_id, 0u); index < PUBLICATIONS_CAP;
         index = publications_next_of(books->pubs, post_id, index + 1u)) {
        const publications_record *record = publications_at(books->pubs, index);
        if (record == NULL || record->due_utc != 0 || !pub_follow_is_unclear(books->follow, record)) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0) return record->pub_id;
    }
    return NULL;
}

void post_known_note_rights(const post_known_books *books, live_words_case *item, const posting_alert_record *record) {
    const publications_record *pub;
    bool can_edit;
    if (books == NULL || item == NULL || record == NULL) return;
    pub = publications_by_id(books->pubs, record->subject);
    can_edit = sent_place_channel_can(books->content, record->channel, EDITORIAL_CHAN_CAN_EDIT);
    item->is_moved = 0u;
    if (pub != NULL) item->is_moved = sent_place_stands(&(sent_place_source){.content = books->content}, pub);
    if (item->is_moved != 0) {
        if (!can_edit) item->is_moved = 0u;
        return;
    }
    item->can_edit = can_edit ? 1u : 0u;
    if (item->is_typed != 0) return;
    item->can_delete = sent_place_channel_can(books->content, record->channel, EDITORIAL_CHAN_CAN_DELETE) ? 1u : 0u;
}

uint8_t post_known_change_is_ended(const post_known_books *books, const posts_entry *entry, uint8_t channel) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *change;
    if (books == NULL || books->pubs == NULL || entry == NULL) return 0u;
    if (!publications_key(entry->post_id, entry->revision, channel, pub_id)) return 0u;
    change = publications_by_id(books->pubs, pub_id);
    return change != NULL && change->due_utc == 0 && change->state == EDITORIAL_PUB_FAILED_STATE ? 1u : 0u;
}

static bool post_known_is_halted_match(const post_known_books *books, const publications_record *pub,
                                       const posting_alert_record *record) {
    if (pub == NULL || pub->channel != record->channel) return false;
    if (memcmp(pub->post_id, record->post_id, EDITORIAL_ID_BYTES) != 0) return false;
    return pub_follow_deletion_waits(books->follow, pub->pub_id, pub->channel);
}

bool post_known_halted_deletion(const post_known_books *books, const posting_alert_record *record) {
    if (books == NULL || books->pubs == NULL || books->follow == NULL || record == NULL) return false;
    if (record->kind != POSTING_ALERT_CHANNEL_HALTED) return false;
    for (uint32_t index = publications_next_of(books->pubs, record->post_id, 0u); index < PUBLICATIONS_CAP;
         index = publications_next_of(books->pubs, record->post_id, index + 1u)) {
        if (post_known_is_halted_match(books, publications_at(books->pubs, index), record)) return true;
    }
    return false;
}

bool post_known_is_double(const post_known_books *books, const posting_alert_record *record) {
    const publications_record *old;
    if (books == NULL || books->pubs == NULL || record == NULL) return false;
    old = publications_by_id(books->pubs, record->subject);
    return old != NULL && pub_follow_newer_is_out(books->follow, books->pubs, old);
}

core_str_t post_known_typed_number(const post_known_books *books, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    if (books == NULL || books->pubs == NULL || pub_id == NULL) return (core_str_t){NULL, 0};
    return pub_follow_typed_number_of(books->pubs, publications_by_id(books->pubs, pub_id));
}

bool post_known_is_left_typed(const post_known_books *books, const posting_alert_record *record) {
    if (books == NULL || record == NULL) return false;
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || record->reason >= POSTING_ALERT_REASON_DELETE_REFUSED) return false;
    return post_known_typed_number(books, record->subject).len > 0u;
}

bool post_known_is_beside_a_new_post(const post_known_books *books, const posting_alert_record *record) {
    const publications_record *old;
    const posts_entry *entry;
    if (books == NULL || books->pubs == NULL || record == NULL) return false;
    old = publications_by_id(books->pubs, record->subject);
    if (old == NULL) return false;
    if (pub_follow_newer_is_out(books->follow, books->pubs, old)) return true;
    entry = posts_find(books->posts, old->post_id);
    return posts_wish_beside(entry, old->revision) == POSTS_WISH_NEWER &&
           posting_answer_lines_can_go_out_beside(books->content, entry);
}

const posting_alert_record *post_known_lost_or_failed(const post_known_books *books, const posts_entry *entry,
                                                      bool *lost) {
    const posting_alert_record *rec = NULL;
    if (lost != NULL) *lost = false;
    if (books == NULL || books->alerts == NULL || entry == NULL) return NULL;
    rec = posting_alerts_lost_of(books->alerts, entry->post_id);
    if (lost != NULL) *lost = rec != NULL;
    if (rec == NULL) rec = posting_alerts_failed_of(books->alerts, entry->post_id);
    return rec;
}
