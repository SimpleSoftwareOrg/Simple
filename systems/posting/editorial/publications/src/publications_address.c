#include <string.h>

#include "systems/posting/editorial/publications/src/publications_glue.h"

static uint32_t publications_address_slot_index(const publications_address_cache *cache,
                                                const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    for (uint32_t index = 0; index < PUBLICATIONS_ADDRESS_CAP; index++) {
        const publications_address_slot *slot = &cache->slots[index];
        if (slot->used != 0 && slot->channel == channel && memcmp(slot->pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) {
            return index;
        }
    }
    return PUBLICATIONS_ADDRESS_CAP;
}

static publications_address_slot *publications_address_slot_for(publications_address_cache *cache,
                                                                const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                                uint8_t channel) {
    uint32_t index = publications_address_slot_index(cache, pub_id, channel);
    publications_address_slot *slot;
    if (index < PUBLICATIONS_ADDRESS_CAP) return &cache->slots[index];
    index = cache->head % PUBLICATIONS_ADDRESS_CAP;
    cache->head = (index + 1u) % PUBLICATIONS_ADDRESS_CAP;
    slot = &cache->slots[index];
    memset(slot, 0, sizeof *slot);
    slot->used = 1u;
    memcpy(slot->pub_id, pub_id, EDITORIAL_ID_BYTES);
    slot->channel = channel;
    return slot;
}

void publications_address_put(publications_address_cache *cache, const channels_address *event, const void *url,
                              size_t len) {
    publications_address_slot *slot;
    uint16_t url_bytes = 0;
    if (cache == NULL || event == NULL || url == NULL) return;
    if (event->channel < 1u || event->channel > EDITORIAL_CHANNELS_MAX) return;
    if (len == 0 || len > EDITORIAL_URL_MAX || event->url_bytes != len) return;
    if (!channels_address_valid(url, len)) return;
    slot = publications_address_slot_for(cache, event->pub_id, event->channel);
    memcpy(&url_bytes, &event->url_bytes, sizeof url_bytes);
    slot->url_bytes = url_bytes;
    memset(slot->url, 0, sizeof slot->url);
    memcpy(slot->url, url, len);
}

channels_address_slice publications_address_get(const publications_address_cache *cache,
                                                const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    channels_address_slice result = {.url = NULL, .bytes = 0, .found = 0, .reserved = {0, 0, 0, 0, 0}};
    uint32_t index;
    const publications_address_slot *slot;
    if (cache == NULL || pub_id == NULL) return result;
    index = publications_address_slot_index(cache, pub_id, channel);
    if (index == PUBLICATIONS_ADDRESS_CAP) return result;
    slot = &cache->slots[index];
    if (slot->url_bytes == 0 || slot->url_bytes > EDITORIAL_URL_MAX) return result;
    result.url = slot->url;
    result.bytes = slot->url_bytes;
    result.found = 1u;
    return result;
}
