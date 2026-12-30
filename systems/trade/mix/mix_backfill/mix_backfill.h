#ifndef SYSTEMS_TRADE_MIX_MIX_BACKFILL_MIX_BACKFILL_H
#define SYSTEMS_TRADE_MIX_MIX_BACKFILL_MIX_BACKFILL_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    MIX_BACKFILL_BOOK_BYTES = 24,
    MIX_BACKFILL_ARGS_BYTES = 1024,
    MIX_BACKFILL_ARENA_BYTES = 16384,
    MIX_BACKFILL_TEXT_BYTES = 256
};

typedef struct mix_backfill_book {
    int64_t asked_us;
    int32_t from_night;
    int32_t to_night;
    uint32_t requests;
    uint32_t reserved;
} mix_backfill_book;

typedef struct mix_backfill_state {
    mix_backfill_book book;
} mix_backfill_state;

typedef struct mix_backfill_scratch {
    _Alignas(16) unsigned char arena[MIX_BACKFILL_ARENA_BYTES];
    char text[MIX_BACKFILL_TEXT_BYTES];
    char args[MIX_BACKFILL_ARGS_BYTES];
} mix_backfill_scratch;

_Static_assert(sizeof(mix_backfill_book) == MIX_BACKFILL_BOOK_BYTES, "the backfill book is 24 bytes");
_Static_assert(offsetof(mix_backfill_book, asked_us) == 0, "asked_us is at 0");
_Static_assert(offsetof(mix_backfill_book, from_night) == 8, "from_night is at 8");
_Static_assert(offsetof(mix_backfill_book, to_night) == 12, "to_night is at 12");
_Static_assert(offsetof(mix_backfill_book, requests) == 16, "requests is at 16");
_Static_assert(offsetof(mix_backfill_book, reserved) == 20, "reserved is at 20");

extern const ev_module mix_backfill_module;

__attribute__((warn_unused_result)) int32_t mix_backfill_nights_in(int32_t first, int32_t last);

#endif
