#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/publications_book/publications_book.h"

uint32_t publications_count(const publications_book *book) {
    return publications_safe_count(book);
}

uint32_t publications_free(const publications_book *book) {
    return PUBLICATIONS_CAP - publications_safe_count(book);
}

const publications_record *publications_by_id(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = publications_find_slot(book, pub_id);
    return slot == PUBLICATIONS_NO_SLOT ? NULL : &book->records[slot];
}

const publications_record *publications_at(const publications_book *book, size_t index) {
    if (book == NULL || index >= publications_safe_count(book) || !publications_slot_valid(book, index)) return NULL;
    return &book->records[index];
}

static uint64_t publications_book_prefix_of(const uint8_t ident[EDITORIAL_ID_BYTES]) {
    uint64_t prefix = 0;
    memcpy(&prefix, ident, sizeof prefix);
    return prefix;
}

uint32_t publications_next_of(const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t from) {
    uint32_t count;
    uint64_t wanted;
    if (book == NULL || post_id == NULL) return PUBLICATIONS_CAP;
    count = publications_safe_count(book);
    wanted = publications_book_prefix_of(post_id);
    for (uint32_t slot = from; slot < count; slot++) {
        const publications_record *record = &book->records[slot];
        if (publications_book_prefix_of(record->post_id) != wanted) continue;
        if (record->state < EDITORIAL_PUB_DUE_STATE || record->state > EDITORIAL_PUB_WAITS_PERSON_STATE) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0) return slot;
    }
    return PUBLICATIONS_CAP;
}

static size_t publications_book_slot_of_record(const publications_book *book, const publications_record *record) {
    uint32_t count = publications_safe_count(book);
    if (book == NULL || record == NULL) return PUBLICATIONS_NO_SLOT;
    for (uint32_t index = 0; index < count; index++) {
        if (&book->records[index] == record) return index;
    }
    return PUBLICATIONS_NO_SLOT;
}

core_str_t publications_remote_id(const publications_book *book, const publications_record *record) {
    size_t slot = publications_book_slot_of_record(book, record);
    if (slot == PUBLICATIONS_NO_SLOT) return (core_str_t){NULL, 0};
    return posting_pub_bounded_slice(book->remote_ids[slot], record->remote_id_bytes, EDITORIAL_REMOTE_ID_MAX);
}

core_str_t publications_url(const publications_book *book, const publications_record *record) {
    size_t slot = publications_book_slot_of_record(book, record);
    if (slot == PUBLICATIONS_NO_SLOT) return (core_str_t){NULL, 0};
    return posting_pub_bounded_slice(book->urls[slot], record->url_bytes, EDITORIAL_URL_MAX);
}

core_str_t publications_text(const publications_book *book, const publications_record *record) {
    size_t slot = publications_book_slot_of_record(book, record);
    if (slot == PUBLICATIONS_NO_SLOT) return (core_str_t){NULL, 0};
    if (record->state != EDITORIAL_PUB_FAILED_STATE && record->state != EDITORIAL_PUB_WAITS_PERSON_STATE) {
        return (core_str_t){NULL, 0};
    }
    return posting_pub_bounded_slice(book->texts[slot], record->text_bytes, EDITORIAL_ERROR_MAX);
}

static publications_channel_view publications_book_build_channel_view(const publications_book *book, uint32_t slot) {
    return posting_pub_channel_view_build(&book->records[slot], book->remote_ids[slot], book->urls[slot]);
}

size_t publications_by_post(const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES],
                            publications_channel_view *out, size_t cap) {
    size_t matched = 0;
    size_t written = 0;
    if (book == NULL || post_id == NULL) return 0;
    for (uint32_t slot = publications_next_of(book, post_id, 0u); slot < PUBLICATIONS_CAP;
         slot = publications_next_of(book, post_id, slot + 1u)) {
        matched++;
        if (out != NULL) {
            publications_channel_view item = publications_book_build_channel_view(book, slot);
            posting_pub_insert_channel_view(out, cap, &written, &item);
        }
    }
    return matched;
}

static bool publications_book_comes_after(const publications_record *record, uint8_t channel, uint32_t revision) {
    return record->channel != channel ? record->channel > channel : record->revision > revision;
}

size_t publications_latest_by_post(const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                   publications_channel_view *out, size_t cap) {
    size_t matched = 0;
    size_t written = 0;
    if (book == NULL || post_id == NULL || out == NULL || cap == 0) return 0;
    for (uint32_t slot = publications_next_of(book, post_id, 0u); slot < PUBLICATIONS_CAP;
         slot = publications_next_of(book, post_id, slot + 1u)) {
        publications_channel_view item = publications_book_build_channel_view(book, slot);
        matched++;
        if (written == cap) {
            if (!publications_book_comes_after(&book->records[slot], out[0].channel, out[0].revision)) continue;
            written--;
            memmove(out, out + 1, written * sizeof *out);
        }
        posting_pub_insert_channel_view(out, cap, &written, &item);
    }
    return matched;
}

bool publications_next_view(const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES], publications_channel_view *item) {
    uint32_t nearest = PUBLICATIONS_CAP;
    if (book == NULL || post_id == NULL || item == NULL) return false;
    for (uint32_t slot = publications_next_of(book, post_id, 0u); slot < PUBLICATIONS_CAP;
         slot = publications_next_of(book, post_id, slot + 1u)) {
        const publications_record *record = &book->records[slot];
        if (!publications_book_comes_after(record, item->channel, item->revision)) continue;
        if (nearest == PUBLICATIONS_CAP || publications_book_comes_after(&book->records[nearest], record->channel, record->revision)) nearest = slot;
    }
    if (nearest == PUBLICATIONS_CAP) return false;
    *item = publications_book_build_channel_view(book, nearest);
    return true;
}

size_t publications_waiting_person(const publications_book *book, const publications_record **out, size_t cap) {
    uint32_t count = publications_safe_count(book);
    size_t matched = 0;
    if (book == NULL) return 0;
    for (uint32_t slot = 0; slot < count; slot++) {
        if (!publications_slot_valid(book, slot) || book->records[slot].state != EDITORIAL_PUB_WAITS_PERSON_STATE) {
            continue;
        }
        if (out != NULL && matched < cap) out[matched] = &book->records[slot];
        matched++;
    }
    return matched;
}

size_t publications_unknown_list(const publications_book *book, publications_unknown_view *out, size_t cap) {
    uint32_t count = publications_safe_count(book);
    size_t matched = 0;
    size_t written = 0;
    if (book == NULL) return 0;
    for (uint32_t slot = 0; slot < count; slot++) {
        if (!publications_slot_valid(book, slot) || book->records[slot].state != EDITORIAL_PUB_UNKNOWN_STATE) {
            continue;
        }
        matched++;
        if (out != NULL) {
            publications_unknown_view item = posting_pub_unknown_view_build(&book->records[slot]);
            posting_pub_insert_unknown_view(out, cap, &written, &item);
        }
    }
    return matched;
}

const publications_channel *publications_channel_of(const publications_book *book, uint8_t channel) {
    return book == NULL ? NULL : posting_pub_channel_of(book->channels, channel);
}

uint8_t publications_outcome_class(const publications_book *book, uint8_t channel) {
    return posting_pub_outcome_class(publications_channel_of(book, channel));
}
