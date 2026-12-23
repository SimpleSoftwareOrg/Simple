#include "systems/posting/editorial/failed_words/failed_words.h"

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/lost_words/lost_words.h"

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
    } else {
        posting_view_buf_cstr(buf, "it was refused, no reason was given");
    }
}

const char *failed_words_action(uint8_t post_state) {
    return post_state == EDITORIAL_POST_SCHEDULED_STATE ? "withdraw" : lost_words_action(post_state);
}

const char *failed_words_do(uint8_t post_state) {
    if (post_state != EDITORIAL_POST_SCHEDULED_STATE) return lost_words_do(post_state);
    return "look at it with show, then withdraw it, call edit, approve it and schedule it again; or only withdraw it";
}
