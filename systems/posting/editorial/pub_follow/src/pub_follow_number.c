#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"

static bool is_live_of(const publications_record *record, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return record != NULL && record->state == EDITORIAL_PUB_LIVE_STATE && memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0;
}

static bool is_typed_send(const publications_record *record) {
    return record->due_utc != 0 && record->is_number_typed != 0 && record->remote_id_bytes != 0;
}

static bool is_taken_down(const pub_follow_state *state, const publications_record *record) {
    const pub_follow_mark *mark = pub_follow_mark_for(state, record->pub_id, record->channel);
    return mark != NULL && mark->state == PUB_FOLLOW_MARK_WITHDRAWN;
}

static bool is_answered_since(const publications_book *book, const publications_record *typed, const publications_record *record) {
    const core_str_t number = publications_remote_id(book, record);
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count && number.len != 0; index++) {
        const publications_record *send = publications_at(book, index);
        core_str_t answered;
        if (!is_live_of(send, record->post_id) || send->channel != record->channel || send->is_number_answered == 0) continue;
        if (send->revision <= typed->revision || send->revision >= record->revision) continue;
        answered = publications_remote_id(book, send);
        if (answered.len == number.len && memcmp(answered.ptr, number.ptr, number.len) == 0) return true;
    }
    return false;
}

bool pub_follow_number_is_typed(const pub_follow_state *state, const publications_book *book, const publications_record *record) {
    uint32_t count = publications_count(book);
    if (record->due_utc != 0) return is_typed_send(record);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *send = publications_at(book, index);
        if (!is_live_of(send, record->post_id) || !is_typed_send(send) || is_taken_down(state, send)) continue;
        if (send->channel != record->channel || send->revision >= record->revision) continue;
        if (!is_answered_since(book, send, record)) return true;
    }
    return false;
}

core_str_t pub_follow_typed_number_of(const pub_follow_state *state, const publications_book *book, const publications_record *record) {
    if (!pub_follow_number_is_typed(state, book, record)) return (core_str_t){NULL, 0};
    return message_number_shown(publications_remote_id(book, record));
}

core_str_t pub_follow_typed_number(const pub_follow_state *state, const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(book, index);
        if (!is_live_of(record, post_id) || pub_follow_mark_for(state, record->pub_id, record->channel) != NULL) continue;
        if (pub_follow_number_is_typed(state, book, record)) return pub_follow_typed_number_of(state, book, record);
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
