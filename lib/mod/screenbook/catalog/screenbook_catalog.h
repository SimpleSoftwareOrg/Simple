#ifndef LIB_MOD_SCREENBOOK_CATALOG_SCREENBOOK_CATALOG_H
#define LIB_MOD_SCREENBOOK_CATALOG_SCREENBOOK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    SCREENBOOK_NAME_BYTES = 40,
    SCREENBOOK_REASON_BYTES = 200,
    SCREENBOOK_TEXT_BYTES = 32768,
    SCREENBOOK_TRIED_BYTES = 32,
    SCREENBOOK_KEPT_BYTES = 40,
    SCREENBOOK_DROPPED_BYTES = 24
};

enum { SCREENBOOK_BLOCK = 1, SCREENBOOK_PAGE = 2, SCREENBOOK_KIND_LAST = 2, SCREENBOOK_KIND_MOST = 255 };

enum { SCREENBOOK_THE_CLUB = 0 };

enum { SCREENBOOK_BY_HAND = 1, SCREENBOOK_BY_AGENT = 2 };

enum { SCREENBOOK_KEPT_TRY = 1, SCREENBOOK_KEPT_AGAIN = 2 };

enum { SCREENBOOK_DROPPED_TRY = 1, SCREENBOOK_DROPPED_STORED = 2, SCREENBOOK_DROPPED_EARLIER = 3 };

typedef struct screenbook_tried {
    uint64_t standard;
    uint32_t number;
    uint32_t made_from;
    uint32_t whose;
    uint32_t person;
    uint8_t kind;
    uint8_t doer;
    uint16_t name_bytes;
    uint16_t reason_bytes;
    uint16_t text_bytes;
} screenbook_tried;

typedef struct screenbook_kept {
    uint64_t standard;
    uint32_t number;
    uint32_t seen;
    uint32_t made_from;
    uint32_t whose;
    uint32_t person;
    uint8_t kind;
    uint8_t doer;
    uint8_t how;
    uint8_t spare_byte;
    uint16_t name_bytes;
    uint16_t reason_bytes;
    uint16_t text_bytes;
    uint16_t spare_code;
} screenbook_kept;

typedef struct screenbook_dropped {
    uint32_t number;
    uint32_t whose;
    uint32_t person;
    uint8_t kind;
    uint8_t doer;
    uint8_t what;
    uint8_t spare_byte;
    uint16_t name_bytes;
    uint16_t reason_bytes;
    uint32_t spare_number;
} screenbook_dropped;

_Static_assert(sizeof(screenbook_tried) == SCREENBOOK_TRIED_BYTES, "screenbook_tried is 32 bytes");
_Static_assert(offsetof(screenbook_tried, number) == 8, "screenbook_tried.number is at 8");
_Static_assert(offsetof(screenbook_tried, made_from) == 12, "screenbook_tried.made_from is at 12");
_Static_assert(offsetof(screenbook_tried, whose) == 16, "screenbook_tried.whose is at 16");
_Static_assert(offsetof(screenbook_tried, person) == 20, "screenbook_tried.person is at 20");
_Static_assert(offsetof(screenbook_tried, kind) == 24, "screenbook_tried.kind is at 24");
_Static_assert(offsetof(screenbook_tried, doer) == 25, "screenbook_tried.doer is at 25");
_Static_assert(offsetof(screenbook_tried, name_bytes) == 26, "screenbook_tried.name_bytes is at 26");
_Static_assert(offsetof(screenbook_tried, reason_bytes) == 28, "screenbook_tried.reason_bytes is at 28");
_Static_assert(offsetof(screenbook_tried, text_bytes) == 30, "screenbook_tried.text_bytes is at 30");
_Static_assert(sizeof(screenbook_kept) == SCREENBOOK_KEPT_BYTES, "screenbook_kept is 40 bytes");
_Static_assert(offsetof(screenbook_kept, number) == 8, "screenbook_kept.number is at 8");
_Static_assert(offsetof(screenbook_kept, seen) == 12, "screenbook_kept.seen is at 12");
_Static_assert(offsetof(screenbook_kept, made_from) == 16, "screenbook_kept.made_from is at 16");
_Static_assert(offsetof(screenbook_kept, whose) == 20, "screenbook_kept.whose is at 20");
_Static_assert(offsetof(screenbook_kept, person) == 24, "screenbook_kept.person is at 24");
_Static_assert(offsetof(screenbook_kept, kind) == 28, "screenbook_kept.kind is at 28");
_Static_assert(offsetof(screenbook_kept, doer) == 29, "screenbook_kept.doer is at 29");
_Static_assert(offsetof(screenbook_kept, how) == 30, "screenbook_kept.how is at 30");
_Static_assert(offsetof(screenbook_kept, spare_byte) == 31, "screenbook_kept.spare_byte is at 31");
_Static_assert(offsetof(screenbook_kept, name_bytes) == 32, "screenbook_kept.name_bytes is at 32");
_Static_assert(offsetof(screenbook_kept, reason_bytes) == 34, "screenbook_kept.reason_bytes is at 34");
_Static_assert(offsetof(screenbook_kept, text_bytes) == 36, "screenbook_kept.text_bytes is at 36");
_Static_assert(offsetof(screenbook_kept, spare_code) == 38, "screenbook_kept.spare_code is at 38");
_Static_assert(sizeof(screenbook_dropped) == SCREENBOOK_DROPPED_BYTES, "screenbook_dropped is 24 bytes");
_Static_assert(offsetof(screenbook_dropped, whose) == 4, "screenbook_dropped.whose is at 4");
_Static_assert(offsetof(screenbook_dropped, person) == 8, "screenbook_dropped.person is at 8");
_Static_assert(offsetof(screenbook_dropped, kind) == 12, "screenbook_dropped.kind is at 12");
_Static_assert(offsetof(screenbook_dropped, doer) == 13, "screenbook_dropped.doer is at 13");
_Static_assert(offsetof(screenbook_dropped, what) == 14, "screenbook_dropped.what is at 14");
_Static_assert(offsetof(screenbook_dropped, spare_byte) == 15, "screenbook_dropped.spare_byte is at 15");
_Static_assert(offsetof(screenbook_dropped, name_bytes) == 16, "screenbook_dropped.name_bytes is at 16");
_Static_assert(offsetof(screenbook_dropped, reason_bytes) == 18, "screenbook_dropped.reason_bytes is at 18");
_Static_assert(offsetof(screenbook_dropped, spare_number) == 20, "screenbook_dropped.spare_number is at 20");

extern const ev_entry screenbook_tried_entry;
extern const ev_entry screenbook_kept_entry;
extern const ev_entry screenbook_dropped_entry;
extern const ev_catalog screenbook_library;

#endif
