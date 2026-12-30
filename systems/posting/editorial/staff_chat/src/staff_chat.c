#include "lib/base/core/units.h"
#include "systems/posting/editorial/staff_chat/staff_chat.h"

#include "systems/posting/editorial/editorial_inputs/editorial_notices.h"

enum { DIGITS_MAX = 18 };

static bool read_number(core_str_t text, int64_t *number) {
    size_t start = text.len > 0u && text.ptr[0] == '-' ? 1u : 0u;
    int64_t value = 0;
    if (text.len <= start || text.len - start > DIGITS_MAX) return false;
    for (size_t place = start; place < text.len; place++) {
        unsigned char byte = (unsigned char)text.ptr[place];
        if (byte < (unsigned char)'0' || byte > (unsigned char)'9') return false;
        value = value * CORE_DECIMAL_BASE + (int64_t)(byte - (unsigned char)'0');
    }
    *number = start != 0u ? -value : value;
    return true;
}

bool staff_chat_read(core_str_t text, int64_t *chat_id) {
    int64_t number = 0;
    if (text.ptr == NULL || text.len < sizeof "-1" - 1u || text.ptr[0] != '-' || text.ptr[1] == '0') return false;
    if (!read_number(text, &number) || !editorial_notices_chat_valid(number)) return false;
    *chat_id = number;
    return true;
}

staff_chat_clash staff_chat_check(core_str_t destination, int64_t chat_id) {
    int64_t number = 0;
    if (chat_id == 0 || destination.ptr == NULL || destination.len == 0u) return STAFF_CHAT_FREE;
    if (!read_number(destination, &number)) return STAFF_CHAT_NAMED;
    return number == chat_id ? STAFF_CHAT_SAME : STAFF_CHAT_FREE;
}

static staff_chat_clash worse(staff_chat_clash found, const posting_route_ids *ids, int64_t chat_id) {
    for (uint32_t index = 0; ids->present != 0u && index < ids->count && index < POSTING_ROUTE_IDS; index++) {
        const posting_route_id *item = &ids->items[index];
        staff_chat_clash next;
        if (item->kind != EDITORIAL_ROUTE_ID_CHAT || item->len > POSTING_ROUTE_ID_BYTES) continue;
        next = staff_chat_check((core_str_t){.ptr = item->value, .len = item->len}, chat_id);
        if (next == STAFF_CHAT_SAME) return next;
        if (next != STAFF_CHAT_FREE) found = next;
    }
    return found;
}

staff_chat_clash staff_chat_meets(const posting_route_table *places, int64_t chat_id) {
    staff_chat_clash found = STAFF_CHAT_FREE;
    for (uint32_t index = 0; index < POSTING_ROUTE_CHANNELS && found != STAFF_CHAT_SAME; index++) {
        found = worse(found, &places->channel_route_ids[index], chat_id);
    }
    for (uint32_t index = 0; index < POSTING_ROUTE_ROUTES && found != STAFF_CHAT_SAME; index++) {
        found = worse(found, &places->route_slot_ids[index], chat_id);
    }
    return found;
}
