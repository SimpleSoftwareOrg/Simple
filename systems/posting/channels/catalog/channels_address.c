#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/catalog/channels_catalog.h"

static bool address_byte_ok(unsigned char byte) {
    if (byte < 0x21u || byte > 0x7Eu) return false;
    return byte != (unsigned char)'\\';
}

static bool address_chars_ok(const unsigned char *src, size_t len) {
    for (size_t index = 0; index < len; index++) {
        if (!address_byte_ok(src[index])) return false;
    }
    return true;
}

static bool authority_ok(const unsigned char *src, size_t len) {
    size_t end = 8u;
    while (end < len && src[end] != (unsigned char)'/' && src[end] != (unsigned char)'?' &&
           src[end] != (unsigned char)'#') {
        if (src[end] == (unsigned char)'@') return false;
        end += 1u;
    }
    if (end == 8u) return false;
    return src[8] != (unsigned char)':';
}

static bool address_letter_same(unsigned char left, unsigned char right) {
    if (left == right) return true;
    if (left < (unsigned char)'A' || left > (unsigned char)'Z') return false;
    return right == (unsigned char)'a' + (left - (unsigned char)'A');
}

static bool query_name_has_word(const unsigned char *name, size_t len, const char *word, size_t word_len) {
    if (word_len == 0u || word_len > len) return false;
    for (size_t pos = 0; pos + word_len <= len; pos++) {
        bool match = true;
        for (size_t idx = 0; idx < word_len; idx++) {
            if (!address_letter_same(name[pos + idx], (unsigned char)word[idx])) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

static bool query_name_sensitive(const unsigned char *name, size_t len) {
    static const char *const words[] = {
        "token", "secret", "key", "auth", "sig", "signature",
        "pass", "password", "credential", "session", "access"
    };
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        size_t word_len = strlen(words[index]);
        if (query_name_has_word(name, len, words[index], word_len)) return true;
    }
    return false;
}

static bool query_ok(const unsigned char *src, size_t start, size_t end) {
    size_t pos = start;
    while (pos < end) {
        size_t sep = pos;
        size_t name_end = pos;
        while (sep < end && src[sep] != (unsigned char)'&' && src[sep] != (unsigned char)';') sep += 1u;
        while (name_end < sep && src[name_end] != (unsigned char)'=') name_end += 1u;
        if (name_end > pos && query_name_sensitive(src + pos, name_end - pos)) return false;
        pos = sep + 1u;
    }
    return true;
}

static bool query_part_ok(const unsigned char *src, size_t len) {
    size_t pos = 8u;
    size_t end;
    while (pos < len && src[pos] != (unsigned char)'?' && src[pos] != (unsigned char)'#') pos += 1u;
    if (pos >= len || src[pos] != (unsigned char)'?') return true;
    end = pos + 1u;
    while (end < len && src[end] != (unsigned char)'#') end += 1u;
    return query_ok(src, pos + 1u, end);
}

bool channels_address_valid(const void *src, size_t len) {
    const unsigned char *bytes = src;
    if (bytes == NULL || len < 10u || len > CHANNELS_ADDRESS_MAX) return false;
    if (memcmp(bytes, "https://", 8u) != 0) return false;
    if (!address_chars_ok(bytes, len)) return false;
    if (!authority_ok(bytes, len)) return false;
    return query_part_ok(bytes, len);
}

static uint32_t address_slot_index(const channels_address_cache *cache, const uint8_t pub_id[CHANNELS_ID_BYTES],
                                   uint8_t channel) {
    for (uint32_t index = 0; index < CHANNELS_ADDRESS_CACHE_CAP; index++) {
        const channels_address_slot *slot = &cache->slots[index];
        if (slot->used != 0 && slot->channel == channel &&
            memcmp(slot->pub_id, pub_id, CHANNELS_ID_BYTES) == 0) {
            return index;
        }
    }
    return CHANNELS_ADDRESS_CACHE_CAP;
}

static channels_address_slot *address_cache_slot(channels_address_cache *cache,
                                                 const uint8_t pub_id[CHANNELS_ID_BYTES], uint8_t channel) {
    uint32_t index = address_slot_index(cache, pub_id, channel);
    channels_address_slot *slot;
    if (index < CHANNELS_ADDRESS_CACHE_CAP) return &cache->slots[index];
    index = cache->head % CHANNELS_ADDRESS_CACHE_CAP;
    cache->head = (index + 1u) % CHANNELS_ADDRESS_CACHE_CAP;
    slot = &cache->slots[index];
    memset(slot, 0, sizeof *slot);
    slot->used = 1u;
    memcpy(slot->pub_id, pub_id, CHANNELS_ID_BYTES);
    slot->channel = channel;
    return slot;
}

void channels_address_cache_put(channels_address_cache *cache, const channels_address *event, const void *url,
                                size_t len) {
    channels_address_slot *slot;
    uint16_t url_bytes = 0;
    if (cache == NULL || event == NULL || url == NULL) return;
    if (event->channel < 1u || event->channel > CHANNELS_CHANNELS_MAX) return;
    if (len == 0 || len > CHANNELS_ADDRESS_MAX || event->url_bytes != len) return;
    if (!channels_address_valid(url, len)) return;
    slot = address_cache_slot(cache, event->pub_id, event->channel);
    memcpy(&url_bytes, &event->url_bytes, sizeof url_bytes);
    slot->url_bytes = url_bytes;
    memset(slot->url, 0, sizeof slot->url);
    memcpy(slot->url, url, len);
}

channels_address_slice channels_address_cache_get(const channels_address_cache *cache,
                                                  const uint8_t pub_id[CHANNELS_ID_BYTES], uint8_t channel) {
    channels_address_slice result = {.url = NULL, .bytes = 0, .found = 0, .reserved = {0, 0, 0, 0, 0}};
    uint32_t index;
    const channels_address_slot *slot;
    if (cache == NULL || pub_id == NULL) return result;
    index = address_slot_index(cache, pub_id, channel);
    if (index == CHANNELS_ADDRESS_CACHE_CAP) return result;
    slot = &cache->slots[index];
    if (slot->url_bytes == 0 || slot->url_bytes > CHANNELS_ADDRESS_MAX) return result;
    result.url = slot->url;
    result.bytes = slot->url_bytes;
    result.found = 1u;
    return result;
}
