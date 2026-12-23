#include "systems/posting/editorial/sent_words/sent_words.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

_Static_assert(sizeof(posting_zone_setting) == sizeof(editorial_rule_zone_set), "a zone entry is copied as it is");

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

static posting_when_moment local_moment(const posting_content_state *content, int64_t utc) {
    posting_zone_setting zone;
    post_local_date local;
    memcpy(&zone, &content->zone, sizeof zone);
    if (utc <= 0 || content->has_zone == 0 || !posting_zone_valid(&zone) || !posting_zone_local_date(&zone, utc, &local)) {
        return (posting_when_moment){.utc = utc};
    }
    return (posting_when_moment){.utc = utc, .year = local.year, .month = local.month, .day = local.day, .hour = local.hour,
                                 .minute = local.minute, .weekday = local.weekday, .is_local = 1u};
}

static void read_starts(const posting_content_state *content, const posting_book_sent *sent, sent_words_event *dest) {
    const int64_t utc = (sent->known & POSTING_BOOK_SENT_START) != 0 ? sent->start_utc : 0;
    dest->sent = local_moment(content, utc);
    dest->now = local_moment(content, dest->now.utc);
}

void sent_words_read(const posting_content_state *content, const uint8_t pub_id[EDITORIAL_ID_BYTES], sent_words_event *dest) {
    const posting_book_pub *pub;
    uint32_t slot = content == NULL ? POSTING_BOOK_PUBS : posting_book_find_pub(content->pubs, pub_id);
    uint32_t post;
    memset(dest, 0, sizeof *dest);
    if (slot >= POSTING_BOOK_PUBS) return;
    pub = &content->pubs[slot];
    post = posting_book_find_post(content->posts, pub->post_id);
    if (post < POSTING_BOOK_POSTS) read_event(posting_lines_event(content, content->posts[post].event_id), dest);
    read_starts(content, &pub->sent, dest);
    dest->is_renamed = title_differs(&pub->sent, dest->title) ? 1u : 0u;
}

bool sent_words_is_known(const sent_words_event *event) { return event != NULL && event->sent.utc > 0; }

bool sent_words_differ(const sent_words_event *event) {
    if (!sent_words_is_known(event)) return false;
    return event->is_renamed != 0 || event->sent.utc != event->now.utc;
}

void sent_words_put_event(posting_view_buf *buf, const sent_words_event *event, const char *lead) {
    if (event == NULL || event->now.utc <= 0) return;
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
