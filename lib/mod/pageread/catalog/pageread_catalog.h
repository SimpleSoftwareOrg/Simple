#ifndef LIB_MOD_PAGEREAD_CATALOG_PAGEREAD_CATALOG_H
#define LIB_MOD_PAGEREAD_CATALOG_PAGEREAD_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    PAGEREAD_WANTED_BYTES = 72,
    PAGEREAD_DONE_BYTES = 40,
    PAGEREAD_CANCEL_BYTES = 8,
    PAGEREAD_HASH_BYTES = 32,
    PAGEREAD_NAME_MOST = 255,
    PAGEREAD_HOST_MOST = 253,
    PAGEREAD_PATH_MOST = 2000,
    PAGEREAD_ITEMS_MOST = 8,
    PAGEREAD_FRAMES_MOST = 8,
    PAGEREAD_ITEMS_BYTES_MOST = PAGEREAD_ITEMS_MOST * (2 + PAGEREAD_NAME_MOST),
    PAGEREAD_FRAMES_BYTES_MOST = PAGEREAD_FRAMES_MOST * (1 + PAGEREAD_HOST_MOST),
    PAGEREAD_TAIL_MOST = 2 * (PAGEREAD_NAME_MOST + PAGEREAD_HOST_MOST + PAGEREAD_PATH_MOST) +
                         PAGEREAD_ITEMS_BYTES_MOST + PAGEREAD_FRAMES_BYTES_MOST,
    PAGEREAD_WANTED_MOST = PAGEREAD_WANTED_BYTES + PAGEREAD_TAIL_MOST,
    PAGEREAD_FLAG_AT = 1,
    PAGEREAD_FLAG_FOCUSED = 2,
    PAGEREAD_FLAG_START_PAGE = 4
};

enum {
    PAGEREAD_KIND_SCREEN = 1,
    PAGEREAD_KIND_LOCATE = 2,
    PAGEREAD_KIND_READY = 3,
    PAGEREAD_KIND_EQUAL = 4,
    PAGEREAD_KIND_CHECKED = 5
};

enum {
    PAGEREAD_YES = 1,
    PAGEREAD_NO = 2,
    PAGEREAD_SIGN_IN = 3,
    PAGEREAD_CHALLENGE = 4,
    PAGEREAD_WRONG_ADDRESS = 5,
    PAGEREAD_NONE = 6,
    PAGEREAD_SEVERAL = 7,
    PAGEREAD_ABOVE = 8,
    PAGEREAD_BELOW = 9,
    PAGEREAD_UNUSABLE = 10,
    PAGEREAD_SILENT = 11,
    PAGEREAD_BAD_REQUEST = 12,
    PAGEREAD_UNMARKED = 13,
    PAGEREAD_UNFOCUSED = 14
};

typedef struct pageread_wanted {
    uint64_t request_num;
    uint32_t text_offset;
    uint32_t text_len;
    uint16_t name_len;
    uint16_t host_len;
    uint16_t path_len;
    uint16_t mark_len;
    uint16_t link_host_len;
    uint16_t link_path_len;
    uint16_t items_len;
    uint16_t frames_len;
    uint16_t at_x;
    uint16_t at_y;
    uint8_t kind;
    uint8_t role;
    uint8_t mark_role;
    uint8_t flags;
    uint8_t text_hash[PAGEREAD_HASH_BYTES];
} pageread_wanted;

typedef struct pageread_done {
    uint64_t request_num;
    uint32_t first_diff;
    uint16_t point_x;
    uint16_t point_y;
    uint8_t outcome;
    uint8_t reserved[7];
    int32_t box_left;
    int32_t box_top;
    int32_t box_width;
    int32_t box_height;
} pageread_done;

typedef struct pageread_cancel {
    uint64_t cancel_num;
} pageread_cancel;

_Static_assert(sizeof(pageread_wanted) == PAGEREAD_WANTED_BYTES, "wanted is 72 bytes");
_Static_assert(offsetof(pageread_wanted, text_offset) == 8, "wanted.text_offset at 8");
_Static_assert(offsetof(pageread_wanted, name_len) == 16, "wanted.name_len at 16");
_Static_assert(offsetof(pageread_wanted, at_x) == 32, "wanted.at_x at 32");
_Static_assert(offsetof(pageread_wanted, kind) == 36, "wanted.kind at 36");
_Static_assert(offsetof(pageread_wanted, text_hash) == 40, "wanted.text_hash at 40");
_Static_assert(sizeof(pageread_done) == PAGEREAD_DONE_BYTES, "done is 40 bytes");
_Static_assert(offsetof(pageread_done, first_diff) == 8, "done.first_diff at 8");
_Static_assert(offsetof(pageread_done, outcome) == 16, "done.outcome at 16");
_Static_assert(offsetof(pageread_done, box_left) == 24, "done.box_left at 24");
_Static_assert(sizeof(pageread_cancel) == PAGEREAD_CANCEL_BYTES, "cancel is 8 bytes");

extern const ev_entry pageread_wanted_entry;
extern const ev_entry pageread_done_entry;
extern const ev_entry pageread_cancel_entry;
extern const ev_catalog pageread_library;

#endif
