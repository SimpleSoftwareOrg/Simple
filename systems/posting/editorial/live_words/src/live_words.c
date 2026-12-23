#include "systems/posting/editorial/live_words/live_words.h"

#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

bool live_words_covers(uint8_t alert_kind, uint8_t reason) {
    return alert_kind == POSTING_ALERT_PUB_ATTENTION && reason >= POSTING_ALERT_REASON_EVENT &&
           reason <= POSTING_ALERT_REASON_CANNOT_DELETE;
}

const char *live_words_action(const live_words_case *item) {
    return item->reason == POSTING_ALERT_REASON_EVENT ? "show" : "withdraw";
}

static bool is_approved(uint8_t post_state) {
    return post_state == EDITORIAL_POST_APPROVED_STATE || post_state == EDITORIAL_POST_SCHEDULED_STATE;
}

static const char *new_version_step(uint8_t post_state, bool is_kept) {
    if (post_state == EDITORIAL_POST_DRAFT) return "a new version is ready: look at it with show, then approve it";
    if (is_approved(post_state)) {
        return "nothing, the new version is approved and replaces the old text by itself";
    }
    return is_kept ? "the text was kept: call show, choose a text, call edit with it, then approve"
                   : "look at it with show, call edit with the new text, then approve";
}

static void put_version_step(posting_view_buf *buf, const live_words_case *item) {
    if (item->is_typed != 0 && is_approved(item->post_state)) {
        posting_view_buf_cstr(buf, "nothing yet; when the other posts of the week are approved, change the message there by hand");
    } else {
        posting_view_buf_cstr(buf, new_version_step(item->post_state, item->is_kept != 0));
        if (item->is_typed != 0) posting_view_buf_cstr(buf, ", then change the message there by hand");
    }
    if (item->is_typed != 0) posting_view_buf_cstr(buf, ": its number was typed by hand, so Simple does not change it");
}

void live_words_typed_change(posting_view_buf *buf) {
    posting_view_buf_cstr(buf, "Simple has changed nothing: the number of the message was typed by hand; the old text is still online, unless the"
                               " message is gone");
}

void live_words_look_first(posting_view_buf *buf, core_str_t number) {
    posting_view_buf_cstr(buf, "look first whether message ");
    if (number.ptr != NULL) posting_view_buf_plain(buf, number.ptr, number.len);
    posting_view_buf_cstr(buf, " is this post, because its number was typed by hand; if it is not, leave that message alone and find this post"
                               " on the channel. Then ");
}

static void put_new_post_step(posting_view_buf *buf, const live_words_case *item) {
    posting_view_buf_cstr(buf, "this channel cannot change a post that is online; if its text is wrong, ");
    if (item->can_delete != 0 && item->is_typed == 0) posting_view_buf_cstr(buf, "call withdraw to take it down");
    else posting_view_buf_cstr(buf, "remove it by hand in the channel and call withdraw");
    posting_view_buf_cstr(buf, ", then edit, approve and schedule it: it goes out as a new post");
}

static void put_refused_change_step(posting_view_buf *buf, const live_words_case *item) {
    posting_view_buf_cstr(buf, item->can_delete != 0 && item->is_typed == 0 ? "call withdraw to take it down" : "delete it there by hand and call withdraw");
    posting_view_buf_cstr(buf, ", then edit, approve and schedule it: it goes out as a new post");
}

void live_words_do(posting_view_buf *buf, const live_words_case *item) {
    if (item->reason == POSTING_ALERT_REASON_EVENT && item->can_edit != 0) {
        put_version_step(buf, item);
    } else if (item->reason == POSTING_ALERT_REASON_EVENT) {
        put_new_post_step(buf, item);
    } else if (item->reason == POSTING_ALERT_REASON_CHANGE_REFUSED) {
        put_refused_change_step(buf, item);
    } else if (item->reason >= POSTING_ALERT_REASON_PLACE_MOVED) {
        posting_view_buf_cstr(buf, "delete it there by hand, then call withdraw: that closes it");
    } else if (item->is_typed != 0) {
        posting_view_buf_cstr(buf, "its number was typed by hand, so Simple does not delete it; if it should not stay online, remove it by hand"
                                   " in the channel and call withdraw");
    } else if (item->can_delete != 0) {
        posting_view_buf_cstr(buf, "if it should not stay online, call withdraw to take it down");
    } else {
        posting_view_buf_cstr(buf, "this channel cannot delete a post; if it should not stay online, remove it by hand in the channel and call withdraw");
    }
}

const char *live_words_left(bool is_double) {
    if (is_double) return "two posts are online: this old one and the new one";
    return "Simple has changed nothing: the old post is still online, so the new text was not sent";
}

void live_words_left_do(posting_view_buf *buf, const live_words_case *item) {
    if (item->can_edit == 0) {
        put_new_post_step(buf, item);
        return;
    }
    put_version_step(buf, item);
    if (item->can_delete == 0 || is_approved(item->post_state)) return;
    posting_view_buf_cstr(buf, "; it replaces the old text there; or call withdraw to take the old post down");
}
