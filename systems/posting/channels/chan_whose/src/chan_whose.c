#include "systems/posting/channels/chan_whose/chan_whose.h"

#include <string.h>

#include "systems/posting/shared/posting_book/posting_book.h"

chan_whose_kind chan_whose_of(const chan_whose_look *look, core_str_t remote_id) {
    chan_whose_kind whose = CHAN_WHOSE_OPEN;
    if (look->content == NULL || look->pub_id == NULL) return CHAN_WHOSE_OPEN;
    for (uint32_t index = 0; index < POSTING_CONTENT_PUBS_CAP; index++) {
        const posting_content_pub *pub = &look->content->pubs[index];
        core_str_t known = {pub->remote_id, pub->remote_id_bytes};
        if (pub->used == 0 || known.len == 0 || known.len > EDITORIAL_REMOTE_ID_MAX) continue;
        if (memcmp(pub->pub_id, look->pub_id, EDITORIAL_ID_BYTES) == 0) {
            return core_str_eq(known, remote_id) ? CHAN_WHOSE_OWN : CHAN_WHOSE_OTHER;
        }
        if (core_str_eq(known, remote_id)) whose = CHAN_WHOSE_OTHER;
    }
    return whose;
}

static const posting_book_post *find_post(const chan_whose_look *look) {
    uint32_t pub = posting_book_find_pub(look->content->pubs, look->pub_id);
    uint32_t post;
    if (pub >= POSTING_BOOK_PUBS) return NULL;
    post = posting_book_find_post(look->content->posts, look->content->pubs[pub].post_id);
    return post < POSTING_BOOK_POSTS ? &look->content->posts[post] : NULL;
}

int64_t chan_whose_event_start(const chan_whose_look *look) {
    const posting_book_post *post;
    if (look->content == NULL || look->pub_id == NULL) return 0;
    post = find_post(look);
    for (uint32_t index = 0; post != NULL && index < POSTING_CONTENT_EVENTS_CAP; index++) {
        const posting_content_event *event = &look->content->events[index];
        if (event->used == 0 || memcmp(event->event_id, post->event_id, EDITORIAL_ID_BYTES) != 0) continue;
        return event->has_core != 0 ? event->start_utc : 0;
    }
    return 0;
}
