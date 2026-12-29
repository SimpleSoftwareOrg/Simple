#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_list.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static change_held_facts held_facts(const post_known_books *books, int64_t now_utc) {
    return (change_held_facts){.alerts = books->alerts, .follow = books->follow, .channels = books->pubs == NULL ? NULL : books->pubs->channels,
                               .now_utc = now_utc};
}

static bool deletion_lacks_key(const post_known_books *books, const publications_record *rec, int64_t now_utc) {
    const goes_out_facts goes = {.content = books->content, .held = held_facts(books, now_utc)};
    const pub_follow_action *action = books->follow == NULL ? NULL : pub_follow_action_for(books->follow, rec->pub_id, rec->channel);
    if (action == NULL || action->operation != EDITORIAL_FOLLOW_OP_DELETE || !pub_follow_waits_to_leave(action)) return false;
    return goes_out_key_of(&goes, rec->channel) == GOES_OUT_KEY_MISSING;
}

change_held_why post_known_held_deletion(const post_known_books *books, const publications_record *rec, int64_t now_utc) {
    const change_held_facts held = held_facts(books, now_utc);
    if (rec == NULL || rec->state != EDITORIAL_PUB_LIVE_STATE) return CHANGE_HELD_NOT;
    if (change_held_by_channel(&held, rec->channel) != CHANGE_HELD_DISABLED && deletion_lacks_key(books, rec, now_utc)) return CHANGE_HELD_NO_KEY;
    return change_held_of(&held, rec->pub_id, rec->channel, EDITORIAL_FOLLOW_OP_DELETE);
}

change_held_why post_known_held_edit(const post_known_books *books, const publications_record *rec, int64_t now_utc) {
    const change_held_facts held = held_facts(books, now_utc);
    change_held_change change = {.operation = EDITORIAL_FOLLOW_OP_EDIT};
    if (rec == NULL || rec->due_utc != 0 || rec->mode != EDITORIAL_MODE_API) return CHANGE_HELD_NOT;
    if (rec->state != EDITORIAL_PUB_DUE_STATE && rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE) return CHANGE_HELD_NOT;
    change.pub_id = rec->pub_id;
    change.channel = rec->channel;
    return change_held_or_locked(&held, &change);
}

static change_held_why held_call(const post_known_books *books, const publications_record *rec, change_held_why why) {
    const uint32_t slot = books->content == NULL ? POSTING_BOOK_PUBS : posting_book_find_pub(books->content->pubs, rec->pub_id);
    if (slot >= POSTING_BOOK_PUBS || books->content->pubs[slot].sent.has_left != 0) return CHANGE_HELD_NOT;
    return books->content->pubs[slot].sent.is_under_way != 0 ? CHANGE_HELD_QUEUED : why;
}

static change_held_why held_send(const post_known_books *books, const publications_record *rec, int64_t now_utc) {
    const change_held_facts held = held_facts(books, now_utc);
    const change_held_why why = change_held_by_key(&held, rec->channel);
    if (rec->state == EDITORIAL_PUB_DUE_STATE) return rec->due_utc != 0 ? why : CHANGE_HELD_NOT;
    if (rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE || rec->due_utc == 0) return CHANGE_HELD_NOT;
    return held_call(books, rec, why);
}

static change_held_why key_over_pause(const post_known_books *books, uint8_t channel, int64_t now_utc, change_held_why why) {
    const goes_out_facts goes = {.content = books->content, .held = held_facts(books, now_utc)};
    return goes_out_key_over_pause(&goes, channel, why);
}

change_held_why post_known_held_send(const post_known_books *books, const publications_record *rec, int64_t now_utc) {
    const change_held_why why = post_known_held_edit(books, rec, now_utc);
    if (rec == NULL || rec->mode != EDITORIAL_MODE_API) return CHANGE_HELD_NOT;
    return key_over_pause(books, rec->channel, now_utc, why == CHANGE_HELD_NOT ? held_send(books, rec, now_utc) : why);
}

bool post_known_pub_stopped(const post_known_books *books, const uint8_t pub_id[EDITORIAL_ID_BYTES], int64_t now_utc) {
    const publications_record *rec = publications_by_id(books->pubs, pub_id);
    if (rec == NULL || !post_known_still_wanted(books, rec)) return false;
    return post_known_stop_of_pub(books, rec) != NULL || post_known_held_send(books, rec, now_utc) != CHANGE_HELD_NOT;
}

uint8_t post_known_held_group(const post_known_books *books, const publications_record *rec, int64_t now_utc) {
    change_held_why why = post_known_held_deletion(books, rec, now_utc);
    if (why == CHANGE_HELD_NOT && !post_known_pub_stopped(books, rec->pub_id, now_utc)) return POSTING_VIEW_GROUP_NONE;
    if (why == CHANGE_HELD_NOT) why = post_known_held_send(books, rec, now_utc);
    if (why == CHANGE_HELD_DISABLED) return POSTING_VIEW_GROUP_DISABLED;
    if (change_held_for_a_key(why)) return POSTING_VIEW_GROUP_PAUSED;
    return why == CHANGE_HELD_PAUSED || why == CHANGE_HELD_QUEUED ? POSTING_VIEW_GROUP_PAUSED : POSTING_VIEW_GROUP_STOPPED;
}

bool post_known_put_unsent_why(const post_known_books *books, posting_view_buf *buf, const publications_record *rec,
                               const char *label) {
    if (rec == NULL || rec->state != EDITORIAL_PUB_FAILED_STATE || rec->mode != EDITORIAL_MODE_API) return false;
    if (publications_text(books->pubs, rec).len == 0) return false;
    if (label != NULL) posting_view_buf_cstr(buf, label);
    else posting_view_buf_part(buf, POSTING_PART_REASON, " reason=");
    post_known_put_failed_why(books, buf, rec);
    return true;
}

static bool ends_unsent(const post_known_books *books, const publications_record *rec, int64_t now_utc) {
    if (rec == NULL || rec->due_utc != 0 || rec->state != EDITORIAL_PUB_DUE_STATE) return false;
    const posts_entry *entry = posts_find(books->posts, rec->post_id);
    return entry != NULL && post_known_phase(books, entry, now_utc) == POSTING_PHASE_OVER;
}

bool post_known_append_stopped(const post_known_books *books, posting_view_buf *buf,
                               const uint8_t pub_id[EDITORIAL_ID_BYTES], int64_t now_utc) {
    const publications_record *rec = publications_by_id(books->pubs, pub_id);
    const posting_alert_record *stop = post_known_stop_of_pub(books, rec);
    const change_held_why why = post_known_held_send(books, rec, now_utc);
    if (ends_unsent(books, rec, now_utc)) {
        posting_view_buf_cstr(buf, "not sent, the event is over");
        return true;
    }
    if (stop == NULL && why == CHANGE_HELD_NOT) return post_known_put_unsent_why(books, buf, rec, "failed, ");
    posting_answer_lines_put_stopped_text(buf, stop, why, post_known_still_wanted(books, rec));
    return true;
}

void post_known_put_pub_reason(const post_known_books *books, posting_view_buf *buf, const publications_record *rec) {
    if (pub_follow_is_unclear(books->follow, rec)) {
        posting_answer_lines_put_lost_pub(buf, rec->due_utc == 0, rec->state == EDITORIAL_PUB_WAITS_PERSON_STATE, true);
        return;
    }
    if (rec->state == EDITORIAL_PUB_FAILED_STATE && rec->due_utc == 0 &&
        pub_follow_change_refused(books->follow, rec->pub_id, rec->channel)) {
        posting_answer_lines_put_refused_change_reason(buf);
        return;
    }
    if (post_known_put_unsent_why(books, buf, rec, NULL)) return;
    if (rec->state != EDITORIAL_PUB_WAITS_PERSON_STATE || rec->reason != EDITORIAL_WAIT_DESK_CONTENT) return;
    posting_answer_lines_put_desk_note(buf, publications_text(books->pubs, rec));
}
