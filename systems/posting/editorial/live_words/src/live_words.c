#include "systems/posting/editorial/live_words/live_words.h"

#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

bool live_words_covers(uint8_t alert_kind, uint8_t reason) {
    return alert_kind == POSTING_ALERT_PUB_ATTENTION && reason >= POSTING_ALERT_REASON_EVENT &&
           reason <= POSTING_ALERT_REASON_CANNOT_DELETE;
}

static bool is_approved(uint8_t post_state) {
    return post_state == EDITORIAL_POST_APPROVED_STATE || post_state == EDITORIAL_POST_SCHEDULED_STATE;
}

static bool is_open_refusal(const live_words_case *item) {
    return item->reason == POSTING_ALERT_REASON_CHANGE_REFUSED && item->can_edit != 0 && item->is_typed == 0;
}

static bool version_approves(const live_words_case *item) {
    return item->is_typed == 0 && item->post_state == EDITORIAL_POST_DRAFT &&
           item->approve_verdict == LIVE_WORDS_APPROVE_TAKES;
}

const char *live_words_action(const live_words_case *item) {
    if (is_open_refusal(item)) return "show";
    if (item->reason == POSTING_ALERT_REASON_CHANGE_REFUSED && item->is_begun != 0) return "show";
    return item->reason == POSTING_ALERT_REASON_EVENT ? "show" : "withdraw";
}

const char *live_words_mark(const live_words_case *item) {
    if (item->reason == POSTING_ALERT_REASON_EVENT && item->can_edit != 0 && version_approves(item)) {
        return "approve";
    }
    if (is_open_refusal(item) && version_approves(item)) {
        return "approve";
    }
    return live_words_action(item);
}

static const char *new_version_step(uint8_t post_state, bool is_kept, uint8_t approve_verdict) {
    if (post_state == EDITORIAL_POST_DRAFT) {
        if (approve_verdict == LIVE_WORDS_APPROVE_TAKES) return "a new version is ready: look at it with show, then approve it";
        if (approve_verdict == LIVE_WORDS_APPROVE_REFUSES) {
            return "look at it with show; `approve` refuses this post now, and show says why";
        }
        return "a new version is ready: look at it with show";
    }
    if (is_approved(post_state)) {
        return "nothing, the new version is approved and replaces the old text by itself";
    }
    return is_kept ? "the text was kept: call show, choose a text, call edit with it, then approve"
                   : "look at it with show, call edit with the new text, then approve";
}

void live_words_typed_step(posting_view_buf *buf, const live_words_case *item, const char *step) {
    if (item->is_typed != 0) posting_view_put_look_first(buf, item->number, POSTING_LINES_LOOK_STEP);
    posting_view_buf_cstr(buf, step);
}

static void put_retry_step(posting_view_buf *buf, const live_words_case *item) {
    uint8_t state = is_approved(item->post_state) ? EDITORIAL_POST_STALE_STATE : item->post_state;
    posting_view_buf_cstr(buf, new_version_step(state, item->is_kept != 0, item->approve_verdict));
}

static void put_version_step(posting_view_buf *buf, const live_words_case *item) {
    if (item->is_typed == 0 && item->is_ended != 0) {
        put_retry_step(buf, item);
        return;
    }
    if (item->is_typed == 0) {
        posting_view_buf_cstr(buf, new_version_step(item->post_state, item->is_kept != 0, item->approve_verdict));
        return;
    }
    if (is_approved(item->post_state)) posting_view_buf_cstr(buf, "nothing yet; when the other posts of the week are approved");
    else posting_view_buf_cstr(buf, new_version_step(item->post_state, item->is_kept != 0, item->approve_verdict));
    posting_view_buf_cstr(buf, ", ");
    live_words_typed_step(buf, item, "change the message there by hand: Simple does not change it");
}

void live_words_typed_change(posting_view_buf *buf) {
    posting_view_buf_cstr(buf, "Simple has changed nothing: the number of the message was typed by hand; the old text is still online, unless the"
                               " message is gone");
}

void live_words_typed_left(posting_view_buf *buf) {
    posting_view_buf_cstr(buf, "the old post is still online, as far as Simple knows: Simple has deleted nothing, because the number of the message"
                               " was typed by hand");
}

void live_words_typed_not_found(posting_view_buf *buf) {
    posting_view_buf_cstr(buf, "a look did not find the message whose number was typed by hand; the post may be online under another number");
}

static const char NEW_POST[] = ", then edit, approve and schedule it: it goes out as a new post";

static bool simple_deletes(const live_words_case *item) {
    return item->can_delete != 0 && item->is_typed == 0 && item->is_withdrawn == 0;
}

static bool can_be_changed(const live_words_case *item) {
    return item->can_edit != 0 && item->is_apart == 0;
}

static void put_new_post_why(posting_view_buf *buf, const live_words_case *item) {
    if (item->is_moved != 0) {
        posting_view_buf_cstr(buf, sent_place_why(item->is_moved));
        posting_view_buf_cstr(buf, ", so Simple cannot change the old post");
        return;
    }
    posting_view_buf_cstr(buf, item->can_edit == 0 ? "this channel cannot change a post that is online"
                                                   : "the new text is for a new post, so Simple does not change the old post");
}

static void put_hand_step(posting_view_buf *buf, const live_words_case *item, const char *step) {
    live_words_typed_step(buf, item, step);
    posting_view_buf_cstr(buf, ", then do what its answer says");
}

static void put_new_post_step(posting_view_buf *buf, const live_words_case *item) {
    if (item->is_begun != 0) {
        posting_view_buf_cstr(buf, "Simple cannot change this post; if its text is wrong, ");
        live_words_typed_step(buf, item, "correct it there by hand");
        return;
    }
    put_new_post_why(buf, item);
    posting_view_buf_cstr(buf, "; if its text is wrong, ");
    if (simple_deletes(item)) posting_view_buf_cstr(buf, "call withdraw to take it down");
    else put_hand_step(buf, item, "remove it by hand in the channel and call withdraw");
    posting_view_buf_cstr(buf, NEW_POST);
}

static void put_refused_change_step(posting_view_buf *buf, const live_words_case *item) {
    if (simple_deletes(item)) posting_view_buf_cstr(buf, "call withdraw to take it down");
    else put_hand_step(buf, item, "delete it there by hand and call withdraw");
    posting_view_buf_cstr(buf, NEW_POST);
}

static void put_unwanted_step(posting_view_buf *buf, const live_words_case *item) {
    if (item->is_typed != 0) {
        posting_view_buf_cstr(buf, "Simple does not delete it; if it should not stay online, ");
        put_hand_step(buf, item, "remove it by hand in the channel and call withdraw");
    } else if (item->can_delete != 0) {
        posting_view_buf_cstr(buf, "if it should not stay online, call withdraw to take it down");
    } else {
        posting_view_buf_cstr(buf, "this channel cannot delete a post; if it should not stay online, remove it by hand in the channel and call withdraw,"
                                   " then do what its answer says");
    }
}

void live_words_do(posting_view_buf *buf, const live_words_case *item) {
    if (item->reason == POSTING_ALERT_REASON_EVENT && item->can_edit != 0) put_version_step(buf, item);
    else if (item->reason == POSTING_ALERT_REASON_EVENT) put_new_post_step(buf, item);
    else if (is_open_refusal(item)) put_retry_step(buf, item);
    else if (item->reason == POSTING_ALERT_REASON_CHANGE_REFUSED && item->is_begun != 0) put_new_post_step(buf, item);
    else if (item->reason == POSTING_ALERT_REASON_CHANGE_REFUSED) put_refused_change_step(buf, item);
    else if (item->reason >= POSTING_ALERT_REASON_PLACE_MOVED) put_hand_step(buf, item, "delete it there by hand, then call withdraw");
    else if (item->reason < POSTING_ALERT_REASON_DELETE_REFUSED) put_hand_step(buf, item, "remove it by hand in the channel and call withdraw");
    else put_unwanted_step(buf, item);
}

const char *live_words_left(bool is_double) {
    if (is_double) return "two posts are online: this old one and the new one";
    return "Simple has changed nothing: the old post is still online, so the new text was not sent";
}

static void put_left_after_start(posting_view_buf *buf, const live_words_case *item) {
    posting_view_buf_cstr(buf, "the new text can not go out any more, because the event has begun; if the text online is wrong, ");
    live_words_typed_step(buf, item, "correct it there by hand");
    posting_view_buf_cstr(buf, simple_deletes(item) ? ", or call withdraw to take the post down"
                                                    : ", or delete it there by hand, call withdraw and do what its answer says");
    posting_view_buf_cstr(buf, "; otherwise this row ends with the event");
}

const char *live_words_left_action(const live_words_case *item) {
    return can_be_changed(item) || item->is_begun != 0 ? "show" : "withdraw";
}

const char *live_words_left_mark(const live_words_case *item) {
    if (can_be_changed(item) && version_approves(item)) {
        return "approve";
    }
    return live_words_left_action(item);
}

void live_words_left_do(posting_view_buf *buf, const live_words_case *item) {
    const bool can_change = can_be_changed(item);
    if (!can_change && item->is_begun != 0) {
        put_left_after_start(buf, item);
        return;
    }
    if (!can_change) {
        put_new_post_step(buf, item);
        return;
    }
    put_version_step(buf, item);
    if (item->can_delete == 0 || item->is_withdrawn != 0 || is_approved(item->post_state)) return;
    posting_view_buf_cstr(buf, "; it replaces the old text there; or call withdraw to take the old post down");
}

static uint8_t version_sends(const live_words_case *item) {
    if (item->is_typed != 0) return 0u;
    return item->post_state != EDITORIAL_POST_DRAFT || item->approve_verdict == LIVE_WORDS_APPROVE_TAKES ? POSTING_SENDS : 0u;
}

uint8_t live_words_sends(const live_words_case *item) {
    const bool is_event = item->reason == POSTING_ALERT_REASON_EVENT;
    const bool is_refused = item->reason == POSTING_ALERT_REASON_CHANGE_REFUSED;
    if ((is_event && item->can_edit != 0) || is_open_refusal(item)) return version_sends(item);
    if (is_event || (is_refused && item->is_begun != 0)) return item->is_begun != 0 ? 0u : POSTING_SENDS;
    return is_refused ? POSTING_SENDS : 0u;
}

uint8_t live_words_left_sends(const live_words_case *item) {
    if (can_be_changed(item)) return version_sends(item);
    return item->is_begun != 0 ? 0u : POSTING_SENDS;
}
