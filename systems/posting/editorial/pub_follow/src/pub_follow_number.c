#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"

static bool is_replaced(const pub_follow_state *state, const publications_record *record) {
    const pub_follow_mark *mark = pub_follow_mark_for(state, record->pub_id, record->channel);
    return mark != NULL && mark->state == PUB_FOLLOW_MARK_SUPERSEDED;
}

const publications_record *pub_follow_number_owner(const pub_follow_state *state, const publications_book *book,
                                                   const publications_record *record, core_str_t number) {
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *other = publications_at(book, index);
        if (other == NULL || other->state != EDITORIAL_PUB_LIVE_STATE || is_replaced(state, other)) continue;
        if (message_number_same(publications_remote_id(book, other), number, other->channel == record->channel)) return other;
    }
    return NULL;
}

core_str_t pub_follow_number_before(const publications_book *book, const publications_record *record) {
    const publications_record *best = NULL;
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *other = publications_at(book, index);
        if (other == NULL || other->state != EDITORIAL_PUB_LIVE_STATE || other->channel != record->channel) continue;
        if (memcmp(other->post_id, record->post_id, EDITORIAL_ID_BYTES) != 0 || other->revision >= record->revision) continue;
        if (best == NULL || other->revision > best->revision) best = other;
    }
    return best == NULL ? (core_str_t){NULL, 0} : publications_remote_id(book, best);
}
