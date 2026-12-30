#ifndef SYSTEMS_TRADE_MIX_MIX_SCHEME_MIX_SCHEME_H
#define SYSTEMS_TRADE_MIX_MIX_SCHEME_MIX_SCHEME_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/mix/catalog/mix_catalog.h"

enum {
    MIX_SCHEME_EVENTS = 1024,
    MIX_SCHEME_SCHEMES = 128,
    MIX_SCHEME_NAME_BYTES = 56,
    MIX_SCHEME_UTC_OFFSET_S = 7200,
    MIX_SCHEME_ARENA_BYTES = 131072,
    MIX_SCHEME_TEXT_BYTES = 1024,
    MIX_SCHEME_CANCELLED = 3
};

enum { MIX_SCHEME_NONE = 0, MIX_SCHEME_OF_NIGHT = 1, MIX_SCHEME_OF_SERIES = 2, MIX_SCHEME_TWO_SERIES = 3 };

typedef struct mix_scheme_event {
    uint8_t identity[MIX_SERIES_BYTES];
    uint8_t series[MIX_SERIES_BYTES];
    int64_t set_us;
    int64_t series_us;
    int64_t name_us;
    char name[MIX_SCHEME_NAME_BYTES];
    int32_t night;
    uint8_t status;
    uint8_t removed;
    uint8_t reserved[2];
} mix_scheme_event;

typedef struct mix_scheme_entry {
    mix_scheme_set key;
    mix_scheme_row rows[MIX_SCHEME_ROWS_MAX];
} mix_scheme_entry;

typedef struct mix_scheme_book {
    mix_scheme_event events[MIX_SCHEME_EVENTS];
    mix_scheme_entry schemes[MIX_SCHEME_SCHEMES];
    uint32_t event_count;
    uint32_t scheme_count;
    uint32_t dropped;
    uint32_t reserved;
} mix_scheme_book;

typedef struct mix_scheme_state {
    mix_scheme_book book;
} mix_scheme_state;

typedef struct mix_scheme_scratch {
    _Alignas(16) unsigned char arena[MIX_SCHEME_ARENA_BYTES];
    char text[MIX_SCHEME_TEXT_BYTES];
    char args[CALL_ARGS_MAX];
    mix_scheme_entry wanted;
} mix_scheme_scratch;

typedef struct mix_scheme_pick {
    const mix_scheme_entry *entry;
    uint64_t source;
} mix_scheme_pick;

typedef struct mix_scheme_visitors {
    uint8_t low;
    uint8_t high;
    uint8_t found;
    uint8_t reserved;
} mix_scheme_visitors;

_Static_assert(sizeof(mix_scheme_event) == 120, "a calendar event is 120 bytes");
_Static_assert(sizeof(mix_scheme_entry) == 384, "a scheme is 384 bytes");
_Static_assert(sizeof(mix_scheme_book) == 172048, "the scheme book is 172,048 bytes");

extern const ev_module mix_scheme_module;

__attribute__((warn_unused_result)) mix_scheme_pick mix_scheme_on(const mix_scheme_book *book, int32_t night);
__attribute__((warn_unused_result)) mix_scheme_visitors mix_scheme_count(const mix_scheme_entry *entry, uint32_t pos_id, int32_t unit_cents);

#endif
