#include "systems/posting/editorial/failed_words/failed_words.h"

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/post_moves/post_moves.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static bool is_old_in_the_way(uint8_t held_why) {
    return held_why == POSTING_APPROVAL_OLD_ONLINE || held_why == POSTING_APPROVAL_OLD_CAME || held_why == POSTING_APPROVAL_UNCLEAR;
}

void failed_words_why(posting_view_buf *buf, const failed_words_case *item) {
    if (item->told.len > 0 && item->told.ptr != NULL) {
        posting_view_buf_plain(buf, item->told.ptr, item->told.len);
    } else if (item->actor == EDITORIAL_PUB_ACTOR_PERSON) {
        posting_view_buf_cstr(buf, "a person reported that it was not posted");
    } else if (item->actor == EDITORIAL_PUB_ACTOR_WORKER) {
        posting_view_buf_cstr(buf, "the desk run ended without posting it");
    } else if (item->http_status != 0) {
        posting_view_buf_cstr(buf, "the platform refused it with status ");
        posting_view_buf_u64(buf, item->http_status);
    } else if (is_old_in_the_way(item->held_why)) {
        posting_view_buf_cstr(buf, "Simple did not send it; an older message of this post may still be online, and a new text is not sent beside it");
    } else if (item->held_why != POSTING_CONTENT_NOT_HELD) {
        posting_view_buf_cstr(buf, "Simple did not send it, the reason is not known");
    } else {
        posting_view_buf_cstr(buf, "it was refused, no reason was given");
    }
}

lost_words_step failed_words_next(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t post_state) {
    static const lost_words_step again = {
        .action = "withdraw", .todo = "look at it with show, then withdraw it, call edit, approve it and schedule it again; or only withdraw it"};
    static const lost_words_step compose = {.action = "withdraw", .todo = "withdraw it; to post it all the same, write it with compose"};
    static const lost_words_step again_online = {
        .action = "withdraw", .todo = "look at it with show, then withdraw it, which takes back the post that is online, call edit, approve it and"
                                      " schedule it again"};
    const lost_words_step settle = lost_words_settle(content, post_id);
    posting_content_approval found;
    if (settle.pub_id != NULL) return settle;
    if (post_state != EDITORIAL_POST_SCHEDULED_STATE) return lost_words_next(content, post_id, post_state);
    if (!posting_content_approval_of(content, post_id, &found)) return again;
    if (post_moves_is_online(&found)) return again_online;
    return found.route_why == POSTING_APPROVAL_NO_ROUTE ? compose : again;
}
