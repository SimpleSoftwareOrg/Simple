#include <string.h>

#include "systems/posting/shared/posting_media/posting_media.h"

static bool id_byte(unsigned char byte) {
    bool upper = byte >= 'A' && byte <= 'Z';
    bool lower = byte >= 'a' && byte <= 'z';
    bool digit = byte >= '0' && byte <= '9';
    return upper || lower || digit || byte == '_' || byte == '-';
}

bool posting_media_container_id(const char *text, uint8_t len) {
    if (text == NULL || len == 0 || len > POSTING_MEDIA_CONTAINER_ID_MAX) return false;
    for (uint8_t pos = 0; pos < len; pos++) {
        if (!id_byte((unsigned char)text[pos])) return false;
    }
    return true;
}

bool posting_media_id_zero(const uint8_t *value, size_t len) {
    for (size_t pos = 0; pos < len; pos++) {
        if (value[pos] != 0) return false;
    }
    return true;
}

bool posting_media_carousel_add(posting_media_carousel_state *state, const posting_media_carousel_item *item) {
    uint8_t index;
    if (state == NULL || item == NULL) return false;
    if (item->total < POSTING_MEDIA_CAROUSEL_MIN || item->total > POSTING_MEDIA_CAROUSEL_MAX) return false;
    if (item->slot < 1 || item->slot > item->total) return false;
    if (!posting_media_container_id(item->container_id, item->id_len)) return false;
    index = item->slot - 1u;
    memset(state->ids[index], 0, POSTING_MEDIA_CONTAINER_ID_MAX + 1);
    memcpy(state->ids[index], item->container_id, item->id_len);
    state->id_lens[index] = item->id_len;
    state->total = item->total;
    state->done = item->slot;
    return true;
}

static bool posting_media_in_range(uint32_t value, uint32_t low, uint32_t high) {
    return value >= low && value <= high;
}

static bool carousel_ready_valid(const posting_media_carousel_ready *ready) {
    if (!posting_media_in_range(ready->channel, 1, POSTING_MEDIA_CHANNELS_MAX)) return false;
    if (!posting_media_in_range(ready->slot, 1, POSTING_MEDIA_CAROUSEL_MAX)) return false;
    if (!posting_media_in_range(ready->total, POSTING_MEDIA_CAROUSEL_MIN, POSTING_MEDIA_CAROUSEL_MAX)) return false;
    if (ready->slot > ready->total) return false;
    if (!posting_media_in_range(ready->container_id_bytes, 1, POSTING_MEDIA_CONTAINER_ID_MAX)) return false;
    return ready->tail != NULL && ready->tail_len == ready->container_id_bytes;
}

bool posting_media_carousel_ready_add(posting_media_carousel_state *state,
                                      const posting_media_carousel_ready *ready) {
    posting_media_carousel_item item;
    uint8_t id_len = 0;
    if (state == NULL || ready == NULL || !carousel_ready_valid(ready)) return false;
    memcpy(&id_len, &ready->tail_len, 1);
    memset(&item, 0, sizeof item);
    item.id_len = id_len;
    item.slot = ready->slot;
    item.total = ready->total;
    memcpy(item.container_id, ready->tail, id_len);
    return posting_media_carousel_add(state, &item);
}

uint8_t posting_media_to_u8(size_t value) {
    uint8_t result = 0;
    size_t capped = value <= UINT8_MAX ? value : UINT8_MAX;
    memcpy(&result, &capped, sizeof result);
    return result;
}

uint16_t posting_media_to_u16(size_t value) {
    uint16_t result = 0;
    size_t capped = value <= UINT16_MAX ? value : UINT16_MAX;
    memcpy(&result, &capped, sizeof result);
    return result;
}

uint32_t posting_media_to_u32(size_t value) {
    uint32_t result = 0;
    size_t capped = value <= UINT32_MAX ? value : UINT32_MAX;
    memcpy(&result, &capped, sizeof result);
    return result;
}

bool posting_media_parse_u32(core_str_t text, uint32_t *val_dest) {
    uint64_t total = 0;
    if (val_dest == NULL || text.ptr == NULL || text.len == 0) return false;
    for (size_t pos = 0; pos < text.len; pos++) {
        unsigned char byte = (unsigned char)text.ptr[pos];
        if (byte < '0' || byte > '9') return false;
        total = total * 10u + (uint64_t)(byte - '0');
        if (total > UINT32_MAX) return false;
    }
    memcpy(val_dest, &total, sizeof *val_dest);
    return true;
}

bool posting_media_item_digit(unsigned char digit, uint8_t *index_out) {
    if (index_out == NULL) return false;
    if (digit == '0') *index_out = 0;
    else if (digit == '1') *index_out = 1;
    else if (digit == '2') *index_out = 2;
    else if (digit == '3') *index_out = 3;
    else return false;
    return true;
}

static uint32_t wait_from_oldest(int64_t oldest_utc, int64_t now_utc) {
    int64_t left = oldest_utc + (int64_t)POSTING_MEDIA_QUOTA_WINDOW_S - now_utc;
    uint32_t result = 0;
    if (left <= 0 || left > (int64_t)POSTING_MEDIA_QUOTA_READ_S) return POSTING_MEDIA_QUOTA_READ_S;
    memcpy(&result, &left, sizeof result);
    return result;
}

static int64_t oldest_in_window(const posting_media_window *window, int64_t now_utc, int64_t cutoff) {
    int64_t oldest_utc = INT64_MAX;
    uint8_t count = window->count > POSTING_MEDIA_WINDOW_CAP ? POSTING_MEDIA_WINDOW_CAP : window->count;
    for (uint8_t step = 0; step < count; step++) {
        uint8_t slot = 0;
        uint32_t wide = ((uint32_t)window->head + step) % POSTING_MEDIA_WINDOW_CAP;
        int64_t stamp;
        memcpy(&slot, &wide, sizeof slot);
        stamp = window->live_utc[slot];
        if (stamp <= cutoff || stamp > now_utc) continue;
        if (stamp < oldest_utc) oldest_utc = stamp;
    }
    return oldest_utc;
}

uint32_t posting_media_quota_wait(uint32_t used, uint32_t total, int64_t now_utc,
                                  const posting_media_window *window) {
    int64_t oldest_utc;
    if (used < total) return 0;
    if (window == NULL || window->live_utc == NULL || window->count == 0) return POSTING_MEDIA_QUOTA_READ_S;
    oldest_utc = oldest_in_window(window, now_utc, now_utc - (int64_t)POSTING_MEDIA_QUOTA_WINDOW_S);
    if (oldest_utc == INT64_MAX) return POSTING_MEDIA_QUOTA_READ_S;
    return wait_from_oldest(oldest_utc, now_utc);
}
