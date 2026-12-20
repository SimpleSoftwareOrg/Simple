#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/publications/src/publications_glue.h"

uint32_t publications_count(const publications_book *book) {
    return publications_safe_count(book);
}

uint32_t publications_free(const publications_book *book) {
    uint32_t count = publications_safe_count(book);
    return PUBLICATIONS_CAP - count;
}

const publications_record *publications_by_id(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = publications_find_slot(book, pub_id);
    return slot == PUBLICATIONS_NO_SLOT ? NULL : &book->records[slot];
}

const publications_record *publications_at(const publications_book *book, size_t index) {
    if (book == NULL || index >= publications_safe_count(book)) return NULL;
    if (!publications_slot_valid(book, index)) return NULL;
    return &book->records[index];
}

static size_t slot_of_record(const publications_book *book, const publications_record *record) {
    uint32_t count = publications_safe_count(book);
    if (book == NULL || record == NULL) return PUBLICATIONS_NO_SLOT;
    for (uint32_t index = 0; index < count; index++) {
        if (&book->records[index] == record) return index;
    }
    return PUBLICATIONS_NO_SLOT;
}

static core_str_t bounded_slice(const char *bytes, uint16_t raw_len, uint16_t cap) {
    core_str_t view = {bytes, raw_len > cap ? cap : raw_len};
    return view;
}

core_str_t publications_remote_id(const publications_book *book, const publications_record *record) {
    size_t slot = slot_of_record(book, record);
    core_str_t empty = {NULL, 0};
    if (slot == PUBLICATIONS_NO_SLOT) return empty;
    return bounded_slice(book->remote_ids[slot], record->remote_id_bytes, EDITORIAL_REMOTE_ID_MAX);
}

core_str_t publications_url(const publications_book *book, const publications_record *record) {
    size_t slot = slot_of_record(book, record);
    core_str_t empty = {NULL, 0};
    if (slot == PUBLICATIONS_NO_SLOT) return empty;
    return bounded_slice(book->urls[slot], record->url_bytes, EDITORIAL_URL_MAX);
}

core_str_t publications_text(const publications_book *book, const publications_record *record) {
    size_t slot = slot_of_record(book, record);
    core_str_t empty = {NULL, 0};
    if (slot == PUBLICATIONS_NO_SLOT) return empty;
    if (record->state != EDITORIAL_PUB_FAILED_STATE && record->state != EDITORIAL_PUB_WAITS_PERSON_STATE) return empty;
    return bounded_slice(book->texts[slot], record->text_bytes, EDITORIAL_ERROR_MAX);
}

static bool channel_comes_before(const publications_channel_view *left, const publications_channel_view *right) {
    if (left->channel != right->channel) return left->channel < right->channel;
    return left->revision < right->revision;
}

static void insert_channel_view(publications_channel_view *out, size_t cap, size_t *written,
                                const publications_channel_view *item) {
    size_t pos;
    if (cap == 0) return;
    if (*written == cap && !channel_comes_before(item, &out[*written - 1u])) return;
    pos = *written < cap ? *written : cap - 1u;
    if (*written < cap) *written += 1u;
    while (pos > 0 && channel_comes_before(item, &out[pos - 1u])) {
        out[pos] = out[pos - 1u];
        pos--;
    }
    out[pos] = *item;
}

static publications_channel_view build_channel_view(const publications_book *book, uint32_t slot) {
    const publications_record *record = &book->records[slot];
    publications_channel_view item;
    memset(&item, 0, sizeof item);
    memcpy(item.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    item.remote_id = bounded_slice(book->remote_ids[slot], record->remote_id_bytes, EDITORIAL_REMOTE_ID_MAX);
    item.url = bounded_slice(book->urls[slot], record->url_bytes, EDITORIAL_URL_MAX);
    item.revision = record->revision;
    item.channel = record->channel;
    item.state = record->state;
    item.confirmed = record->confirmed;
    return item;
}

size_t publications_by_post(const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES],
                            publications_channel_view *out, size_t cap) {
    uint32_t count = publications_safe_count(book);
    size_t matched = 0;
    size_t written = 0;
    if (book == NULL || post_id == NULL) return 0;
    for (uint32_t slot = 0; slot < count; slot++) {
        if (!publications_slot_valid(book, slot)) continue;
        if (memcmp(book->records[slot].post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        matched++;
        if (out != NULL) {
            publications_channel_view item = build_channel_view(book, slot);
            insert_channel_view(out, cap, &written, &item);
        }
    }
    return matched;
}

size_t publications_waiting_person(const publications_book *book, const publications_record **out, size_t cap) {
    uint32_t count = publications_safe_count(book);
    size_t matched = 0;
    if (book == NULL) return 0;
    for (uint32_t slot = 0; slot < count; slot++) {
        if (!publications_slot_valid(book, slot)) continue;
        if (book->records[slot].state != EDITORIAL_PUB_WAITS_PERSON_STATE) continue;
        if (out != NULL && matched < cap) out[matched] = &book->records[slot];
        matched++;
    }
    return matched;
}

static bool unknown_comes_before(const publications_unknown_view *left, const publications_unknown_view *right) {
    return left->next_check_utc < right->next_check_utc;
}

static void insert_unknown_view(publications_unknown_view *out, size_t cap, size_t *written,
                                const publications_unknown_view *item) {
    size_t pos;
    if (cap == 0) return;
    if (*written == cap && !unknown_comes_before(item, &out[*written - 1u])) return;
    pos = *written < cap ? *written : cap - 1u;
    if (*written < cap) *written += 1u;
    while (pos > 0 && unknown_comes_before(item, &out[pos - 1u])) {
        out[pos] = out[pos - 1u];
        pos--;
    }
    out[pos] = *item;
}

static publications_unknown_view build_unknown_view(const publications_record *record) {
    publications_unknown_view item;
    memset(&item, 0, sizeof item);
    item.record = record;
    item.next_check_utc = record->next_check_utc;
    item.checks_done = record->checks_done;
    item.reason = record->reason;
    item.channel = record->channel;
    return item;
}

size_t publications_unknown_list(const publications_book *book, publications_unknown_view *out, size_t cap) {
    uint32_t count = publications_safe_count(book);
    size_t matched = 0;
    size_t written = 0;
    if (book == NULL) return 0;
    for (uint32_t slot = 0; slot < count; slot++) {
        if (!publications_slot_valid(book, slot)) continue;
        if (book->records[slot].state != EDITORIAL_PUB_UNKNOWN_STATE) continue;
        matched++;
        if (out != NULL) {
            publications_unknown_view item = build_unknown_view(&book->records[slot]);
            insert_unknown_view(out, cap, &written, &item);
        }
    }
    return matched;
}

const publications_channel *publications_channel_of(const publications_book *book, uint8_t channel) {
    if (book == NULL || channel == 0 || channel > EDITORIAL_CHANNELS_MAX) return NULL;
    if (book->channels[channel - 1u].channel != channel) return NULL;
    return &book->channels[channel - 1u];
}

uint8_t publications_outcome_class(const publications_book *book, uint8_t channel) {
    const publications_channel *found = publications_channel_of(book, channel);
    if (found == NULL || found->has_desc == 0) return PUBLICATIONS_NO_CLASS;
    return found->outcome_class;
}
