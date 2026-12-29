#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SEEN_ICASH_SEEN_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SEEN_ICASH_SEEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/outside/shared/outside_money/outside_money.h"

enum {
    ICASH_SEEN_CAP = 512,
    ICASH_SEEN_GROUPS = 128,
    ICASH_SEEN_FULL_EVERY_S = 21600,
    ICASH_SEEN_AGAIN_S = 3600,
    ICASH_SEEN_READERS = 1,
    ICASH_SEEN_COPIES_MAX = 8
};

typedef struct icash_seen_row {
    uint32_t pos_id;
    uint32_t key;
    uint64_t item;
    uint64_t name;
    uint64_t held_item;
    int64_t put_at_us;
} icash_seen_row;

typedef struct icash_seen_group {
    uint32_t group;
    uint32_t reserved;
    uint64_t row;
    uint64_t name;
    uint64_t item_name;
    int64_t put_at_us;
    int64_t item_put_at_us;
} icash_seen_group;

typedef struct icash_seen_rows {
    int64_t full_at_us;
    uint32_t count;
    uint8_t full;
    uint8_t overflow;
    uint8_t readers;
    uint8_t groups_full;
    icash_seen_row rows[ICASH_SEEN_CAP];
    int64_t groups_full_at_us;
    uint64_t page_go;
    uint32_t group_count;
    uint16_t page_operation;
    uint8_t page_opens;
    uint8_t reserved;
    icash_seen_group groups[ICASH_SEEN_GROUPS];
} icash_seen_rows;

typedef struct icash_seen_state {
    icash_seen_rows rows;
} icash_seen_state;

_Static_assert(sizeof(icash_seen_row) == 40, "a seen row is 40 bytes");
_Static_assert(sizeof(icash_seen_group) == 48, "a seen group is 48 bytes");
_Static_assert(sizeof(icash_seen_rows) == 40 + 40 * ICASH_SEEN_CAP + 48 * ICASH_SEEN_GROUPS, "the selector icash.seen is 26,664 bytes");

typedef struct icash_seen_view {
    const icash_seen_rows *rows;
    const outside_money_money *money;
    int64_t now_us;
} icash_seen_view;

typedef struct icash_seen_category {
    pos_group name;
    pos_put_category row;
} icash_seen_category;

extern const ev_module icash_seen_module;

__attribute__((warn_unused_result)) uint64_t icash_seen_digest(const void *bytes, size_t count);
__attribute__((warn_unused_result)) const icash_seen_row *icash_seen_find(const icash_seen_rows *seen, uint32_t pos_id);
__attribute__((warn_unused_result)) uint32_t icash_seen_between(const icash_seen_rows *seen, uint32_t low, uint32_t high);
__attribute__((warn_unused_result)) uint32_t icash_seen_live_between(const outside_money_money *money, uint32_t low, uint32_t high);
__attribute__((warn_unused_result)) bool icash_seen_live(const outside_money_money *money, uint32_t pos_id);
__attribute__((warn_unused_result)) bool icash_seen_open(const icash_seen_view *seen, uint32_t listed);
__attribute__((warn_unused_result)) bool icash_seen_same(const icash_seen_view *seen, const pos_put_item *put, const pos_put_name *name);
__attribute__((warn_unused_result)) const icash_seen_group *icash_seen_group_find(const icash_seen_rows *seen, uint32_t group);
__attribute__((warn_unused_result)) bool icash_seen_group_told(const icash_seen_view *seen, const pos_group *put);
__attribute__((warn_unused_result)) bool icash_seen_category_same(const icash_seen_view *seen, const icash_seen_category *put);
__attribute__((warn_unused_result)) bool icash_seen_taken(const icash_seen_row *row, const pos_put_item *put);
__attribute__((warn_unused_result)) bool icash_seen_lately(int64_t put_at_us, int64_t now_us);
__attribute__((warn_unused_result)) uint32_t icash_seen_copies(const icash_seen_view *seen, const pos_put_item *put);

#endif
