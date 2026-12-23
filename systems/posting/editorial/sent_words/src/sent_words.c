#include "systems/posting/editorial/sent_words/sent_words.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

static void read_event(const posting_content_event *event, sent_words_event *dest) {
    if (event == NULL) return;
    if (event->has_name != 0) dest->title = (core_str_t){event->name, event->name_len};
    if (event->has_core != 0) dest->now.utc = event->start_utc;
}

static bool title_differs(const posting_book_sent *sent, core_str_t title) {
    uint8_t now[POSTING_BOOK_HASH_BYTES];
    if ((sent->known & POSTING_BOOK_SENT_TITLE) == 0 || title.len == 0) return false;
    return sha256_of(title.ptr, title.len, now) && memcmp(now, sent->title_hash, sizeof now) != 0;
}

sent_words_event sent_words_read(const posting_content_state *content, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    sent_words_event found = {0};
    const posting_book_pub *pub;
    uint32_t slot = content == NULL ? POSTING_BOOK_PUBS : posting_book_find_pub(content->pubs, pub_id);
    uint32_t post;
    if (slot >= POSTING_BOOK_PUBS) return found;
    pub = &content->pubs[slot];
    post = posting_book_find_post(content->posts, pub->post_id);
    if (post < POSTING_BOOK_POSTS) read_event(posting_lines_event(content, content->posts[post].event_id), &found);
    if ((pub->sent.known & POSTING_BOOK_SENT_START) != 0) found.sent.utc = pub->sent.start_utc;
    found.is_renamed = title_differs(&pub->sent, found.title) ? 1u : 0u;
    return found;
}

bool sent_words_differ(const sent_words_event *event) {
    if (event->sent.utc <= 0) return false;
    return event->is_renamed != 0 || event->sent.utc != event->now.utc;
}

void sent_words_put_event(posting_view_buf *buf, const sent_words_event *event, const char *lead) {
    if (event->now.utc <= 0) return;
    posting_view_buf_cstr(buf, lead);
    if (event->title.len > 0) {
        posting_view_buf_cstr(buf, "\"");
        posting_view_buf_plain(buf, event->title.ptr, event->title.len);
        posting_view_buf_cstr(buf, "\"");
    } else {
        posting_view_buf_cstr(buf, "the event");
    }
    posting_view_buf_cstr(buf, " that starts on ");
    posting_when_put_time(buf, &event->now);
}

void sent_words_put_old(posting_view_buf *buf, const sent_words_event *event) {
    if (!sent_words_differ(event)) return;
    posting_view_buf_cstr(buf, "; the post still names ");
    if (event->is_renamed != 0) posting_view_buf_cstr(buf, "the earlier title of the event, and ");
    posting_when_put_time(buf, &event->sent);
    posting_view_buf_cstr(buf, " as its start");
}
