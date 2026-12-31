#ifndef SYSTEMS_TRADE_MIX_MIX_FREE_MIX_FREE_H
#define SYSTEMS_TRADE_MIX_MIX_FREE_MIX_FREE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/mix/catalog/mix_catalog.h"

enum {
    MIX_FREE_NIGHTS = 1024,
    MIX_FREE_REASON_ROOM = 208,
    MIX_FREE_NIGHT_BYTES = 224,
    MIX_FREE_BOOK_BYTES = 229392
};

typedef struct mix_free_night {
    int64_t set_us;
    int32_t night;
    uint16_t people;
    uint8_t reserved[2];
    char reason[MIX_FREE_REASON_ROOM];
} mix_free_night;

typedef struct mix_free_book {
    mix_free_night nights[MIX_FREE_NIGHTS];
    uint32_t count;
    uint32_t sets;
    uint32_t dropped;
    uint32_t reserved;
} mix_free_book;

typedef struct mix_free_state {
    mix_free_book book;
} mix_free_state;

_Static_assert(sizeof(mix_free_night) == MIX_FREE_NIGHT_BYTES, "a free-entrance night is 224 bytes");
_Static_assert(sizeof(mix_free_book) == MIX_FREE_BOOK_BYTES, "the free-entrance book is 229,392 bytes");
_Static_assert(offsetof(mix_free_night, set_us) == 0, "set_us is at 0");
_Static_assert(offsetof(mix_free_night, night) == 8, "night is at 8");
_Static_assert(offsetof(mix_free_night, people) == 12, "people is at 12");
_Static_assert(offsetof(mix_free_night, reason) == 16, "reason is at 16");
_Static_assert(MIX_FREE_REASON_ROOM > MIX_FREE_REASON_MAX, "reason holds 200 bytes and a NUL");

extern const ev_module mix_free_module;

__attribute__((warn_unused_result)) const mix_free_night *mix_free_night_of(const mix_free_book *book, int32_t night);
__attribute__((warn_unused_result)) uint16_t mix_free_people_on(const mix_free_book *book, int32_t night);
__attribute__((warn_unused_result)) bool mix_free_has_room(const mix_free_book *book, int32_t night);

#endif
