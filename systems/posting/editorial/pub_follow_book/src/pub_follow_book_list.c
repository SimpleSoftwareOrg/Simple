#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_list.h"

const publications_record *pub_follow_list_at(const pub_follow_list *list, uint32_t index) {
    return posting_pub_slot_valid(list->records, list->count, index) ? &list->records[index] : NULL;
}

static bool is_change_without_number(const publications_record *record) {
    return record->due_utc == 0 && record->remote_id_bytes == 0;
}

static bool is_live_before(const publications_record *other, const publications_record *record) {
    if (other == NULL || other->state != EDITORIAL_PUB_LIVE_STATE || other->channel != record->channel) return false;
    return other->revision < record->revision && memcmp(other->post_id, record->post_id, EDITORIAL_ID_BYTES) == 0;
}

const publications_record *pub_follow_list_before(const pub_follow_list *list, const publications_record *record) {
    const publications_record *best = NULL;
    for (uint32_t index = 0; index < list->count; index++) {
        const publications_record *other = pub_follow_list_at(list, index);
        if (!is_live_before(other, record) || is_change_without_number(other)) continue;
        if (best == NULL || other->revision > best->revision) best = other;
    }
    return best;
}

const publications_record *pub_follow_list_source(const pub_follow_list *list, const publications_record *record) {
    return is_change_without_number(record) ? pub_follow_list_before(list, record) : record;
}

bool pub_follow_list_is_typed(const pub_follow_list *list, const publications_record *record) {
    const publications_record *source = pub_follow_list_source(list, record);
    return source != NULL && source->remote_id_bytes != 0 && source->is_number_typed != 0;
}

static bool may_be_online(const publications_record *record) {
    return record->state == EDITORIAL_PUB_LIVE_STATE || record->state == EDITORIAL_PUB_IN_FLIGHT_STATE || publications_unclear(record);
}

static bool pub_follow_book_is_newer_send(const publications_record *record, const publications_record *old) {
    if (record == NULL || record->due_utc == 0 || record->revision <= old->revision || record->channel != old->channel) {
        return false;
    }
    return may_be_online(record) && memcmp(record->post_id, old->post_id, EDITORIAL_ID_BYTES) == 0;
}

bool pub_follow_list_newer_is_out(const pub_follow_list *list, const pub_follow_state *state, const publications_record *old) {
    if (list == NULL || old == NULL) return false;
    for (uint32_t index = 0; index < list->count; index++) {
        const publications_record *record = pub_follow_list_at(list, index);
        if (!pub_follow_book_is_newer_send(record, old)) continue;
        if (pub_follow_mark_for(state, record->pub_id, record->channel) == NULL) return true;
    }
    return false;
}

static pub_follow_list pub_follow_book_list_of(const publications_book *book) {
    return (pub_follow_list){.records = book == NULL ? NULL : book->records, .count = publications_count(book)};
}

bool pub_follow_lost_is_moot(const pub_follow_state *state, const publications_record *record) {
    if (record == NULL || !publications_unclear(record)) return false;
    if (pub_follow_is_gone(state, record->pub_id, record->channel)) return true;
    return pub_follow_message_is_gone(state, pub_follow_action_for(state, record->pub_id, record->channel));
}

bool pub_follow_is_unclear(const pub_follow_state *state, const publications_record *record) {
    return record != NULL && publications_unclear(record) && !pub_follow_lost_is_moot(state, record);
}

bool pub_follow_newer_is_out(const pub_follow_state *state, const publications_book *book, const publications_record *old) {
    pub_follow_list list;
    if (book == NULL || old == NULL) return false;
    list = pub_follow_book_list_of(book);
    return pub_follow_list_newer_is_out(&list, state, old);
}

core_str_t pub_follow_typed_number_of(const publications_book *book, const publications_record *record) {
    pub_follow_list list;
    if (book == NULL || record == NULL) return (core_str_t){NULL, 0};
    list = pub_follow_book_list_of(book);
    if (!pub_follow_list_is_typed(&list, record)) return (core_str_t){NULL, 0};
    return message_number_shown(publications_remote_id(book, pub_follow_list_source(&list, record)));
}
