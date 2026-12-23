#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"

static bool is_live_of(const publications_record *record, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return record != NULL && record->state == EDITORIAL_PUB_LIVE_STATE && memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0;
}

static bool is_change_without_number(const publications_record *record) {
    return record->due_utc == 0 && record->remote_id_bytes == 0;
}

static const publications_record *record_before(const publications_book *book, const publications_record *record) {
    const publications_record *best = NULL;
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *other = publications_at(book, index);
        if (!is_live_of(other, record->post_id) || other->channel != record->channel || other->revision >= record->revision) continue;
        if (!is_change_without_number(other) && (best == NULL || other->revision > best->revision)) best = other;
    }
    return best;
}

bool pub_follow_number_is_typed(const publications_book *book, const publications_record *record) {
    const publications_record *source = is_change_without_number(record) ? record_before(book, record) : record;
    return source != NULL && source->remote_id_bytes != 0 && source->is_number_typed != 0;
}

core_str_t pub_follow_typed_number_of(const publications_book *book, const publications_record *record) {
    if (!pub_follow_number_is_typed(book, record)) return (core_str_t){NULL, 0};
    return message_number_shown(publications_remote_id(book, record));
}

core_str_t pub_follow_typed_number(const pub_follow_state *state, const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(book, index);
        if (!is_live_of(record, post_id) || pub_follow_mark_for(state, record->pub_id, record->channel) != NULL) continue;
        if (pub_follow_number_is_typed(book, record)) return pub_follow_typed_number_of(book, record);
    }
    return (core_str_t){NULL, 0};
}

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
    const publications_record *best = record_before(book, record);
    return best == NULL ? (core_str_t){NULL, 0} : publications_remote_id(book, best);
}
