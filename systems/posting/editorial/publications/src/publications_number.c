#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/publications/src/publications_glue.h"

static bool is_earlier_of_post(const publications_record *other, const publications_record *record) {
    return other->remote_id_bytes != 0 && other->channel == record->channel && other->revision < record->revision &&
           memcmp(other->post_id, record->post_id, EDITORIAL_ID_BYTES) == 0;
}

static const publications_record *taken_from(const publications_book *book, const publications_record *record, core_str_t number) {
    const publications_record *best = NULL;
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *other = publications_at(book, index);
        if (!is_earlier_of_post(other, record) || (best != NULL && best->revision > other->revision)) continue;
        if (message_number_same(publications_remote_id(book, other), number, true)) best = other;
    }
    return best;
}

static bool has_typed_source(const publications_book *book, const publications_record *record, bool is_person, core_str_t number) {
    const publications_record *source;
    if (is_person && record->due_utc != 0) return true;
    source = taken_from(book, record, number);
    return source == NULL || source->is_number_typed != 0;
}

static bool is_noted(const publications_book *book, const publications_record *record, core_str_t number) {
    if (number.len == 0 || number.ptr == NULL) return true;
    return record->state == EDITORIAL_PUB_LIVE_STATE && core_str_eq(publications_remote_id(book, record), number);
}

bool publications_typed_by(const publications_book *book, const publications_record *record, uint8_t actor, core_str_t number) {
    const bool is_person = actor != EDITORIAL_PUB_ACTOR_SYSTEM;
    if (is_noted(book, record, number)) return record->is_number_typed != 0;
    if (!is_person && record->is_number_answered != 0) return false;
    if (!is_person && record->is_number_typed != 0) return true;
    return has_typed_source(book, record, is_person, number);
}

static bool is_found_by_look(const publications_book *book, const publications_record *record, core_str_t number) {
    const publications_record *source = taken_from(book, record, number);
    if (is_noted(book, record, number)) return record->is_number_found != 0;
    if (source != NULL) return source->is_number_found != 0;
    return record->is_number_typed == 0 || record->is_number_found != 0;
}

bool publications_keeps_number(const publications_book *book, const publications_record *record, uint8_t actor, core_str_t number) {
    if (actor != EDITORIAL_PUB_ACTOR_SYSTEM || record->state != EDITORIAL_PUB_LIVE_STATE || record->remote_id_bytes == 0) return false;
    return number.len != 0 && !message_number_same(publications_remote_id(book, record), number, true);
}

void publications_note_number(publications_book *book, uint32_t slot, uint8_t actor, core_str_t number) {
    publications_record *record = &book->records[slot];
    const bool is_typed = publications_typed_by(book, record, actor, number);
    const bool is_told = actor != EDITORIAL_PUB_ACTOR_SYSTEM && number.len != 0;
    record->is_number_found = is_typed && !is_told && is_found_by_look(book, record, number) ? 1u : 0u;
    record->is_number_typed = is_typed ? 1u : 0u;
    if (is_typed) record->is_number_answered = 0;
}

bool publications_first_found(const publications_book *book, const publications_record *record, uint8_t actor, core_str_t number) {
    if (actor != EDITORIAL_PUB_ACTOR_SYSTEM || is_noted(book, record, number)) return false;
    if (publications_keeps_number(book, record, actor, number) || !publications_typed_by(book, record, actor, number)) return false;
    return is_found_by_look(book, record, number);
}
