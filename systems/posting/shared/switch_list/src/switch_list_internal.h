#ifndef SYSTEMS_POSTING_SHARED_SWITCH_LIST_SRC_SWITCH_LIST_INTERNAL_H
#define SYSTEMS_POSTING_SHARED_SWITCH_LIST_SRC_SWITCH_LIST_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/switch_list/switch_list.h"

enum {
    SWITCH_LIST_PACKED_BYTES = 56,
    SWITCH_LIST_JOIN_BYTES = 37,
    SWITCH_LIST_PACK_PUB = 16,
    SWITCH_LIST_PACK_DUE = 32,
    SWITCH_LIST_PACK_WEEK_SUM = 40,
    SWITCH_LIST_PACK_REVISION = 48,
    SWITCH_LIST_PACK_KIND = 52,
    SWITCH_LIST_PACK_WEEK = 53,
    SWITCH_LIST_PACK_WAITS = 54,
    SWITCH_LIST_PACK_UNDER_WAY = 55,
    SWITCH_LIST_JOIN_XOR = 5,
    SWITCH_LIST_CODE_HALF_BYTES = 8,
    SWITCH_LIST_ASCII_SPACE = 32,
    SWITCH_LIST_ASCII_QUOTE = 34
};

typedef struct switch_list_page_view {
    uint32_t places[SWITCH_LIST_PAGE];
    uint32_t count;
    uint32_t start;
} switch_list_page_view;

bool switch_list_read_place(const switch_list_ask *ask, uint32_t place, switch_list_item *out);
bool switch_list_page_select(const switch_list_ask *ask, const switch_list_sum *sum, switch_list_page_view *out);

#endif
