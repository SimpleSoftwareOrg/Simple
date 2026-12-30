#include <string.h>

#include "lib/base/core/parse.h"
#include "systems/posting/shared/posting_route/posting_route.h"

core_str_t posting_route_id_of(const posting_route_ids *ids, uint8_t kind) {
    if (ids == NULL || ids->present == 0 || kind == 0) return (core_str_t){NULL, 0};
    for (uint8_t index = 0; index < ids->count && index < POSTING_ROUTE_IDS; index++) {
        const posting_route_id *item = &ids->items[index];
        if (item->kind == kind && item->len > 0 && item->len <= POSTING_ROUTE_ID_BYTES) {
            return (core_str_t){item->value, item->len};
        }
    }
    return (core_str_t){NULL, 0};
}

static bool id_is_plain(const unsigned char *bytes, uint8_t len) {
    if (len == 0 || len > POSTING_ROUTE_ID_BYTES || bytes == NULL) return false;
    for (uint8_t index = 0; index < len; index++) {
        if (!core_ascii_visible(bytes[index])) return false;
    }
    return true;
}

static bool read_one(const posting_route_ids_input *input, uint8_t index, uint32_t offset, posting_route_id *item) {
    uint8_t kind = input->kinds[index];
    uint8_t len = input->lens[index];
    const unsigned char *bytes = input->bytes != NULL ? input->bytes + offset : NULL;
    if (index >= input->count) return kind == 0 && len == 0;
    if (kind < 1 || kind > POSTING_ROUTE_ID_KINDS || !id_is_plain(bytes, len)) return false;
    item->kind = kind;
    item->len = len;
    memcpy(item->value, bytes, len);
    return true;
}

bool posting_route_read_ids(const posting_route_ids_input *input, posting_route_ids *dest) {
    uint32_t total = 0;
    uint32_t offset = 0;
    for (uint8_t index = 0; index < POSTING_ROUTE_IDS; index++) total += input->lens[index];
    if (total != input->len || input->count > POSTING_ROUTE_IDS) return false;
    memset(dest, 0, sizeof *dest);
    for (uint8_t index = 0; index < POSTING_ROUTE_IDS; index++) {
        if (!read_one(input, index, offset, &dest->items[index])) return false;
        offset += input->lens[index];
    }
    dest->present = 1;
    dest->count = input->count;
    return true;
}

static bool names_a_slot(uint16_t route_id, uint8_t channel) {
    return route_id <= POSTING_ROUTE_ROUTES && channel >= 1 && channel <= POSTING_ROUTE_CHANNELS;
}

static void replace_ids(posting_route_ids *held, posting_route_ids *before, const posting_route_ids *ids) {
    if (!posting_route_same_place(held, ids)) *before = *held;
    *held = *ids;
}

bool posting_route_take_ids(posting_route_table *table, const posting_route_ids *ids) {
    if (!names_a_slot(ids->route_id, ids->channel)) return false;
    if (ids->route_id == 0) replace_ids(&table->channel_route_ids[ids->channel - 1u], &table->channel_ids_before[ids->channel - 1u], ids);
    else replace_ids(&table->route_slot_ids[ids->route_id - 1u], &table->route_ids_before[ids->route_id - 1u], ids);
    return true;
}

bool posting_route_take_story(posting_route_table *table, uint16_t route_id, uint8_t channel, uint8_t story) {
    uint8_t value = story != 0 ? POSTING_ROUTE_SAYS_STORY : POSTING_ROUTE_SAYS_POST;
    if (!names_a_slot(route_id, channel) || story > 1) return false;
    if (route_id == 0) table->channel_story[channel - 1u] = value;
    else table->route_story[route_id - 1u] = value;
    return true;
}

bool posting_route_take_account(posting_route_table *table, uint8_t channel, uint8_t account) {
    if (!names_a_slot(0, channel)) return false;
    if (account != POSTING_ROUTE_ACCOUNT_TEST && account != POSTING_ROUTE_ACCOUNT_LIVE) return false;
    table->channel_account[channel - 1u] = account;
    return true;
}

uint8_t posting_route_account_of(const posting_route_table *table, uint8_t channel) {
    if (!names_a_slot(0, channel)) return 0;
    return table->channel_account[channel - 1u] == POSTING_ROUTE_ACCOUNT_TEST ? POSTING_ROUTE_ACCOUNT_TEST : POSTING_ROUTE_ACCOUNT_LIVE;
}
