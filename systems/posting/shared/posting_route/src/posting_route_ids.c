#include <string.h>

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
        if (bytes[index] < 0x21u || bytes[index] > 0x7Eu) return false;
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
    uint32_t total = (uint32_t)input->lens[0] + input->lens[1] + input->lens[2] + input->lens[3];
    uint32_t offset = 0;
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
