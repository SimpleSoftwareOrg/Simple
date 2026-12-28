#ifndef SYSTEMS_POSTING_SHARED_SWITCH_LIST_SWITCH_LIST_H
#define SYSTEMS_POSTING_SHARED_SWITCH_LIST_SWITCH_LIST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

enum { SWITCH_LIST_ID_BYTES = 16, SWITCH_LIST_PAGE = 16, SWITCH_LIST_CODE_CHARS = 16, SWITCH_LIST_FIRST_WORDS = 60 };

typedef enum switch_list_kind { SWITCH_LIST_NEW_POST = 1, SWITCH_LIST_NEW_TEXT = 2, SWITCH_LIST_DELETION = 3 } switch_list_kind;

typedef enum switch_list_week { SWITCH_LIST_WEEK_SAME = 0, SWITCH_LIST_WEEK_CHANGED = 1, SWITCH_LIST_WEEK_UNWATCHED = 2 } switch_list_week;

typedef enum switch_list_waits {
    SWITCH_LIST_WAITS_NOTHING = 0, SWITCH_LIST_WAITS_KEY = 1, SWITCH_LIST_WAITS_ENABLED = 2, SWITCH_LIST_WAITS_SWITCH = 3,
    SWITCH_LIST_WAITS_PLACE = 4, SWITCH_LIST_WAITS_QUIET_DAY = 5, SWITCH_LIST_WAITS_TOO_LONG = 6, SWITCH_LIST_WAITS_WORD = 7
} switch_list_waits;

typedef struct switch_list_item {
    uint8_t post_id[SWITCH_LIST_ID_BYTES];
    uint8_t pub_id[SWITCH_LIST_ID_BYTES];
    int64_t due_utc;
    uint64_t week_sum;
    uint32_t revision;
    uint8_t kind;
    uint8_t week;
    uint8_t waits;
    uint8_t is_under_way;
    core_str_t text;
} switch_list_item;

typedef bool (*switch_list_read)(const void *facts, uint32_t place, switch_list_item *out);

typedef struct switch_list_ask {
    const void *facts;
    switch_list_read read;
    const posting_zone_setting *zone;
    const char *tool;
    int64_t now_utc;
    uint32_t places;
    uint32_t from;
    uint8_t channel;
    uint8_t is_code_wrong;
    uint8_t reserved[6];
} switch_list_ask;

typedef struct switch_list_text {
    char *data;
    size_t cap;
    size_t used;
    bool is_full;
    uint8_t reserved[7];
} switch_list_text;

typedef struct switch_list_sum {
    uint32_t count;
    uint32_t changed;
    char code[SWITCH_LIST_CODE_CHARS + 1];
    uint8_t reserved[7];
} switch_list_sum;

void switch_list_sum_of(const switch_list_ask *ask, switch_list_sum *out);
void switch_list_write(switch_list_text *text, const switch_list_ask *ask, const switch_list_sum *sum);
bool switch_list_code_fits(const switch_list_sum *sum, core_str_t given);

_Static_assert(sizeof(switch_list_item) == 72, "switch_list_item is 72 bytes");
_Static_assert(sizeof(switch_list_ask) == 56, "switch_list_ask is 56 bytes");
_Static_assert(sizeof(switch_list_text) == 32, "switch_list_text is 32 bytes");
_Static_assert(sizeof(switch_list_sum) == 32, "switch_list_sum is 32 bytes");

#endif
