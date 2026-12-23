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

static const char *new_version_step(uint8_t post_state) {
    if (post_state == EDITORIAL_POST_DRAFT) return "a new version is ready: look at it with show, then approve it";
    if (post_state == EDITORIAL_POST_APPROVED_STATE || post_state == EDITORIAL_POST_SCHEDULED_STATE) {
        return "nothing, the new version is approved and replaces the old text by itself";
    }
    return "look at it with show, call edit with the right text, then approve it";
}

static void put_new_post_step(posting_view_buf *buf, const live_words_case *item) {
    posting_view_buf_cstr(buf, "this channel cannot change a post that is online; if its text is wrong, ");
    posting_view_buf_cstr(buf, item->can_delete != 0 ? "call withdraw to take it down" : "remove it by hand in the channel and call withdraw");
    posting_view_buf_cstr(buf, ", then edit, approve and schedule it: it goes out as a new post");
}

static void put_refused_change_step(posting_view_buf *buf, const live_words_case *item) {
    posting_view_buf_cstr(buf, item->can_delete != 0 ? "call withdraw to take it down" : "delete it there by hand and call withdraw");
    posting_view_buf_cstr(buf, ", then edit, approve and schedule it: it goes out as a new post");
}

void live_words_do(posting_view_buf *buf, const live_words_case *item) {
    if (item->reason == POSTING_ALERT_REASON_EVENT && item->can_edit != 0) {
        posting_view_buf_cstr(buf, new_version_step(item->post_state));
    } else if (item->reason == POSTING_ALERT_REASON_EVENT) {
        put_new_post_step(buf, item);
    } else if (item->reason == POSTING_ALERT_REASON_CHANGE_REFUSED) {
        put_refused_change_step(buf, item);
    } else if (item->reason >= POSTING_ALERT_REASON_PLACE_MOVED) {
        posting_view_buf_cstr(buf, "delete it there by hand, then call withdraw: that closes it");
    } else if (item->can_delete != 0) {
        posting_view_buf_cstr(buf, "if it should not stay online, call withdraw to take it down");
    } else {
        posting_view_buf_cstr(buf, "this channel cannot delete a post; if it should not stay online, remove it by hand in the channel and call withdraw");
    }
}
