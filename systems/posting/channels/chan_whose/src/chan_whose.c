#include "systems/posting/channels/chan_whose/chan_whose.h"

#include <string.h>

#include "systems/posting/shared/posting_book/posting_book.h"

static bool has_number(const posting_content_pub *pub) {
    return pub->used != 0 && pub->remote_id_bytes != 0 && pub->remote_id_bytes <= EDITORIAL_REMOTE_ID_MAX;
}

static chan_whose_kind held_by(const posting_content_pub *pub) {
    return pub->is_match != 0 && pub->is_closed == 0 ? CHAN_WHOSE_MAYBE : CHAN_WHOSE_OTHER;
}

static const uint8_t *post_of(const chan_whose_look *look) {
    const uint32_t slot = posting_book_find_pub(look->content->pubs, look->pub_id);
    return slot < POSTING_BOOK_PUBS ? look->content->pubs[slot].post_id : NULL;
}

static bool says_nothing(const posting_content_pub *pub, const uint8_t *post_id) {
    return pub->is_refused != 0 && (post_id == NULL || memcmp(pub->post_id, post_id, EDITORIAL_ID_BYTES) != 0);
}

bool chan_whose_is_closed(const chan_whose_look *look) {
    uint32_t slot;
    if (look->content == NULL || look->pub_id == NULL) return false;
    slot = posting_book_find_pub(look->content->pubs, look->pub_id);
    return slot < POSTING_BOOK_PUBS && look->content->pubs[slot].is_closed != 0;
}

chan_whose_kind chan_whose_of(const chan_whose_look *look, core_str_t remote_id) {
    chan_whose_kind whose = CHAN_WHOSE_OPEN;
    const uint8_t *post_id;
    if (look->content == NULL || look->pub_id == NULL) return CHAN_WHOSE_OPEN;
    post_id = post_of(look);
    for (uint32_t index = 0; index < POSTING_CONTENT_PUBS_CAP; index++) {
        const posting_content_pub *pub = &look->content->pubs[index];
        core_str_t known = {pub->remote_id, pub->remote_id_bytes};
        if (!has_number(pub)) continue;
        if (memcmp(pub->pub_id, look->pub_id, EDITORIAL_ID_BYTES) == 0) {
            return core_str_eq(known, remote_id) ? CHAN_WHOSE_OWN : CHAN_WHOSE_OTHER;
        }
        if (!says_nothing(pub, post_id) && core_str_eq(known, remote_id) && whose != CHAN_WHOSE_OTHER) whose = held_by(pub);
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
