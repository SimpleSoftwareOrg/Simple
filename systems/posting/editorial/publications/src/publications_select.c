#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "systems/posting/editorial/publications/src/publications_glue.h"

uint32_t publications_count(const publications_book *book) { return publications_safe_count(book); }
uint32_t publications_free(const publications_book *book) { return PUBLICATIONS_CAP - publications_safe_count(book); }
const publications_record *publications_by_id(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = publications_find_slot(book, pub_id);
    return slot == PUBLICATIONS_NO_SLOT ? NULL : &book->records[slot];
}
const publications_record *publications_at(const publications_book *book, size_t index) {
    if (book == NULL || index >= publications_safe_count(book) || !publications_slot_valid(book, index)) return NULL;
    return &book->records[index];
}
bool publications_unclear(const publications_record *record) {
    if (record->state == EDITORIAL_PUB_UNKNOWN_STATE) return true;
    return record->state == EDITORIAL_PUB_WAITS_PERSON_STATE && record->reason == EDITORIAL_WAIT_UNKNOWN;
}
bool publications_is_held_change(const publications_book *book, const posts_entry *entry) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *record;
    if (book == NULL || !publications_key(entry->post_id, entry->revision, entry->channel, pub_id)) return false;
    record = publications_by_id(book, pub_id);
    return record != NULL && record->state == EDITORIAL_PUB_FAILED_STATE && record->due_utc == 0;
}
static size_t slot_of_record(const publications_book *book, const publications_record *record) {
    uint32_t count = publications_safe_count(book);
    if (book == NULL || record == NULL) return PUBLICATIONS_NO_SLOT;
    for (uint32_t index = 0; index < count; index++) { if (&book->records[index] == record) return index; }
    return PUBLICATIONS_NO_SLOT;
}
core_str_t publications_remote_id(const publications_book *book, const publications_record *record) {
    size_t slot = slot_of_record(book, record);
    return slot == PUBLICATIONS_NO_SLOT ? (core_str_t){NULL, 0}
                                        : posting_pub_bounded_slice(book->remote_ids[slot], record->remote_id_bytes, EDITORIAL_REMOTE_ID_MAX);
}
core_str_t publications_url(const publications_book *book, const publications_record *record) {
    size_t slot = slot_of_record(book, record);
    return slot == PUBLICATIONS_NO_SLOT ? (core_str_t){NULL, 0} : posting_pub_bounded_slice(book->urls[slot], record->url_bytes, EDITORIAL_URL_MAX);
}
core_str_t publications_text(const publications_book *book, const publications_record *record) {
    size_t slot = slot_of_record(book, record);
    if (slot == PUBLICATIONS_NO_SLOT) return (core_str_t){NULL, 0};
    if (record->state != EDITORIAL_PUB_FAILED_STATE && record->state != EDITORIAL_PUB_WAITS_PERSON_STATE) return (core_str_t){NULL, 0};
    return posting_pub_bounded_slice(book->texts[slot], record->text_bytes, EDITORIAL_ERROR_MAX);
}
static publications_channel_view build_channel_view(const publications_book *book, uint32_t slot) {
    return posting_pub_channel_view_build(&book->records[slot], book->remote_ids[slot], book->urls[slot]);
}
size_t publications_by_post(const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES], publications_channel_view *out, size_t cap) {
    uint32_t count = publications_safe_count(book); size_t matched = 0; size_t written = 0;
    if (book == NULL || post_id == NULL) return 0;
    for (uint32_t slot = 0; slot < count; slot++) {
        if (!publications_slot_valid(book, slot) || memcmp(book->records[slot].post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        matched++;
        if (out != NULL) { publications_channel_view item = build_channel_view(book, slot);
            posting_pub_insert_channel_view(out, cap, &written, &item); } }
    return matched;
}
size_t publications_waiting_person(const publications_book *book, const publications_record **out, size_t cap) {
    uint32_t count = publications_safe_count(book); size_t matched = 0;
    if (book == NULL) return 0;
    for (uint32_t slot = 0; slot < count; slot++) {
        if (!publications_slot_valid(book, slot) || book->records[slot].state != EDITORIAL_PUB_WAITS_PERSON_STATE) continue;
        if (out != NULL && matched < cap) out[matched] = &book->records[slot];
        matched++;
    }
    return matched;
}
size_t publications_unknown_list(const publications_book *book, publications_unknown_view *out, size_t cap) {
    uint32_t count = publications_safe_count(book); size_t matched = 0; size_t written = 0;
    if (book == NULL) return 0;
    for (uint32_t slot = 0; slot < count; slot++) {
        if (!publications_slot_valid(book, slot) || book->records[slot].state != EDITORIAL_PUB_UNKNOWN_STATE) continue;
        matched++;
        if (out != NULL) { publications_unknown_view item = posting_pub_unknown_view_build(&book->records[slot]);
            posting_pub_insert_unknown_view(out, cap, &written, &item); } }
    return matched;
}
const publications_channel *publications_channel_of(const publications_book *book, uint8_t channel) {
    return book == NULL ? NULL : posting_pub_channel_of(book->channels, channel);
}
uint8_t publications_outcome_class(const publications_book *book, uint8_t channel) {
    return posting_pub_outcome_class(publications_channel_of(book, channel));
}
