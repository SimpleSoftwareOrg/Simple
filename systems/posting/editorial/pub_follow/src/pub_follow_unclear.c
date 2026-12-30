#include <string.h>

#include "systems/posting/editorial/pub_follow/pub_follow.h"

static bool is_of_post(const publications_record *record, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return record != NULL && memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0;
}

const uint8_t *pub_follow_unclear_of(const pub_follow_state *follow, const publications_book *pubs, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                     bool is_change) {
    for (uint32_t index = publications_next_of(pubs, post_id, 0u); index < PUBLICATIONS_CAP;
         index = publications_next_of(pubs, post_id, index + 1u)) {
        const publications_record *record = publications_at(pubs, index);
        if (!is_of_post(record, post_id) || !pub_follow_is_unclear(follow, record)) continue;
        if ((record->due_utc == 0) == is_change) return record->pub_id;
    }
    return NULL;
}

const publications_record *pub_follow_online_of(const publications_book *pubs, const posting_content_state *content, const posts_entry *entry) {
    const posting_book_pub *online = posting_book_online(content->pubs, entry->post_id);
    if (online == NULL || entry->state == EDITORIAL_POST_WITHDRAWN_STATE) return NULL;
    return publications_by_id(pubs, online->pub_id);
}
