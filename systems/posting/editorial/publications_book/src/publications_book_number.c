#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/publications_book/publications_book.h"

static bool publications_book_is_earlier_of_post(const publications_record *other, const publications_record *record) {
    return other->remote_id_bytes != 0 && other->channel == record->channel && other->revision < record->revision &&
           memcmp(other->post_id, record->post_id, EDITORIAL_ID_BYTES) == 0;
}

static const publications_record *publications_book_taken_from(const publications_book *book,
                                                               const publications_record *record,
                                                               core_str_t number) {
    const publications_record *best = NULL;
    for (uint32_t index = publications_next_of(book, record->post_id, 0u); index < PUBLICATIONS_CAP;
         index = publications_next_of(book, record->post_id, index + 1u)) {
        const publications_record *other = publications_at(book, index);
        if (!publications_book_is_earlier_of_post(other, record)) continue;
        if (best != NULL && best->revision > other->revision) continue;
        if (number.len == 0 || message_number_same(publications_remote_id(book, other), number, true)) best = other;
    }
    return best;
}

static bool publications_book_has_typed_source(const publications_book *book, const publications_record *record,
                                               bool is_person, core_str_t number) {
    const publications_record *source;
    if (is_person && record->due_utc != 0) return true;
    source = publications_book_taken_from(book, record, number);
    if (source != NULL) return source->is_number_typed != 0;
    if (is_person || record->due_utc != 0) return is_person;
    source = publications_book_taken_from(book, record, (core_str_t){NULL, 0});
    return source != NULL && source->is_number_typed != 0;
}

static bool publications_book_is_known_or_empty(const publications_book *book, const publications_record *record,
                                                core_str_t number) {
    if (number.len == 0 || number.ptr == NULL) return true;
    return record->state == EDITORIAL_PUB_LIVE_STATE && core_str_eq(publications_remote_id(book, record), number);
}

bool publications_typed_by(const publications_book *book, const publications_record *record, uint8_t actor, core_str_t number) {
    bool is_person;
    if (book == NULL || record == NULL) return false;
    if (publications_book_is_known_or_empty(book, record, number)) return record->is_number_typed != 0;
    is_person = actor != EDITORIAL_PUB_ACTOR_SYSTEM;
    if (!is_person && record->is_number_answered != 0) return false;
    if (!is_person && record->is_number_typed != 0) return true;
    return publications_book_has_typed_source(book, record, is_person, number);
}
