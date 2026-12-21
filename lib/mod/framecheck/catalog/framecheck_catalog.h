#ifndef LIB_MOD_FRAMECHECK_CATALOG_FRAMECHECK_CATALOG_H
#define LIB_MOD_FRAMECHECK_CATALOG_FRAMECHECK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    FRAMECHECK_WANTED_BYTES = 88,
    FRAMECHECK_DONE_BYTES = 48,
    FRAMECHECK_HASH_BYTES = 32,
    FRAMECHECK_TOL_MAX = 100
};

enum {
    FRAMECHECK_KIND_HASH = 1,
    FRAMECHECK_KIND_CROP = 2
};

enum {
    FRAMECHECK_MATCH = 1,
    FRAMECHECK_NO_MATCH = 2,
    FRAMECHECK_FRAME_MISSING = 3,
    FRAMECHECK_REF_MISSING = 4,
    FRAMECHECK_FRAME_BAD = 5,
    FRAMECHECK_REF_BAD = 6,
    FRAMECHECK_REQUEST_BAD = 7
};

typedef struct framecheck_wanted {
    uint64_t request_num;
    uint8_t frame_hash[FRAMECHECK_HASH_BYTES];
    uint8_t ref_hash[FRAMECHECK_HASH_BYTES];
    uint16_t left;
    uint16_t top;
    uint16_t width;
    uint16_t height;
    uint8_t kind;
    uint8_t tol_pct;
    uint8_t delta;
    uint8_t reserved[5];
} framecheck_wanted;

typedef struct framecheck_done {
    uint64_t request_num;
    uint8_t outcome;
    uint8_t reserved[3];
    uint32_t differing;
    uint8_t digest[FRAMECHECK_HASH_BYTES];
} framecheck_done;

_Static_assert(sizeof(framecheck_wanted) == FRAMECHECK_WANTED_BYTES, "wanted is 88 bytes");
_Static_assert(offsetof(framecheck_wanted, frame_hash) == 8, "wanted.frame_hash at 8");
_Static_assert(offsetof(framecheck_wanted, ref_hash) == 40, "wanted.ref_hash at 40");
_Static_assert(offsetof(framecheck_wanted, left) == 72, "wanted.left at 72");
_Static_assert(offsetof(framecheck_wanted, top) == 74, "wanted.top at 74");
_Static_assert(offsetof(framecheck_wanted, width) == 76, "wanted.width at 76");
_Static_assert(offsetof(framecheck_wanted, height) == 78, "wanted.height at 78");
_Static_assert(offsetof(framecheck_wanted, kind) == 80, "wanted.kind at 80");
_Static_assert(offsetof(framecheck_wanted, tol_pct) == 81, "wanted.tol_pct at 81");
_Static_assert(offsetof(framecheck_wanted, delta) == 82, "wanted.delta at 82");
_Static_assert(offsetof(framecheck_wanted, reserved) == 83, "wanted.reserved at 83");
_Static_assert(sizeof(framecheck_done) == FRAMECHECK_DONE_BYTES, "done is 48 bytes");
_Static_assert(offsetof(framecheck_done, outcome) == 8, "done.outcome at 8");
_Static_assert(offsetof(framecheck_done, reserved) == 9, "done.reserved at 9");
_Static_assert(offsetof(framecheck_done, differing) == 12, "done.differing at 12");
_Static_assert(offsetof(framecheck_done, digest) == 16, "done.digest at 16");

extern const ev_entry framecheck_wanted_entry;
extern const ev_entry framecheck_done_entry;
extern const ev_catalog framecheck_library;

#endif
