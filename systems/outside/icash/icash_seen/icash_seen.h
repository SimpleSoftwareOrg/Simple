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
    ICASH_SEEN_FULL_EVERY_S = 3600,
    ICASH_SEEN_COPIES_MAX = 8
};

typedef struct icash_seen_row {
    uint32_t pos_id;
    uint32_t reserved;
    uint64_t item;
    uint64_t name;
} icash_seen_row;

typedef struct icash_seen_rows {
    int64_t full_at_us;
    uint32_t count;
    uint8_t full;
    uint8_t overflow;
    uint8_t reserved[2];
    icash_seen_row rows[ICASH_SEEN_CAP];
} icash_seen_rows;

typedef struct icash_seen_state {
    icash_seen_rows rows;
} icash_seen_state;

_Static_assert(sizeof(icash_seen_row) == 24, "a seen row is 24 bytes");
_Static_assert(sizeof(icash_seen_rows) == 16 + 24 * ICASH_SEEN_CAP, "the selector icash.seen is 12,304 bytes");

typedef struct icash_seen_view {
    const icash_seen_rows *rows;
    const outside_money_money *money;
} icash_seen_view;

extern const ev_module icash_seen_module;

uint64_t icash_seen_digest(const void *bytes, size_t count);
const icash_seen_row *icash_seen_find(const icash_seen_rows *seen, uint32_t pos_id);
uint32_t icash_seen_between(const icash_seen_rows *seen, uint32_t low, uint32_t high);
uint32_t icash_seen_live_between(const outside_money_money *money, uint32_t low, uint32_t high);
bool icash_seen_live(const outside_money_money *money, uint32_t pos_id);
bool icash_seen_open(const icash_seen_view *seen, uint32_t listed);
bool icash_seen_same(const icash_seen_view *seen, const pos_put_item *put, const pos_put_name *name);
uint32_t icash_seen_copies(const icash_seen_view *seen, const pos_put_item *put);

#endif
