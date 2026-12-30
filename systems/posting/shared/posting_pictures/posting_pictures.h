#ifndef SYSTEMS_POSTING_SHARED_POSTING_PICTURES_POSTING_PICTURES_H
#define SYSTEMS_POSTING_SHARED_POSTING_PICTURES_POSTING_PICTURES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    POSTING_PICTURES_ID_BYTES = 16,
    POSTING_PICTURES_NAME_BYTES = 32,
    POSTING_PICTURES_NAMES_BYTES = 128,
    POSTING_PICTURES_ADDRESS_MAX = 256,
    POSTING_PICTURES_PER_POST = 4,
    POSTING_PICTURES_PER_EVENT = 16,
    POSTING_PICTURES_ROWS = 128,
    POSTING_PICTURES_IMAGE_BYTES = 296,
    POSTING_PICTURES_ROW_BYTES = 1216,
    POSTING_PICTURES_BOOK_BYTES = 155656
};

typedef enum posting_pictures_why {
    POSTING_PICTURES_OK = 0,
    POSTING_PICTURES_HAS_EVENT = 1,
    POSTING_PICTURES_TOO_MANY = 2,
    POSTING_PICTURES_BAD_FORM = 3,
    POSTING_PICTURES_BAD_NAME = 4,
    POSTING_PICTURES_BAD_ADDRESS = 5,
    POSTING_PICTURES_OUTSIDE_BASE = 6,
    POSTING_PICTURES_FULL = 7
} posting_pictures_why;

typedef enum posting_pictures_base_rc {
    POSTING_PICTURES_BASE_REFUSED = 0,
    POSTING_PICTURES_BASE_SAME = 1,
    POSTING_PICTURES_BASE_CHANGED = 2
} posting_pictures_base_rc;

typedef struct posting_pictures_image {
    uint16_t order;
    uint8_t var_len;
    uint8_t reserved;
    uint16_t url_len;
    uint8_t pad[2];
    char variant[POSTING_PICTURES_NAME_BYTES];
    char url[POSTING_PICTURES_ADDRESS_MAX];
} posting_pictures_image;

typedef struct posting_pictures_change {
    uint8_t event_id[POSTING_PICTURES_ID_BYTES];
    uint8_t count;
    uint8_t cut;
    uint8_t reserved[6];
    const void *images;
    uint32_t bytes;
    uint32_t pad;
} posting_pictures_change;

typedef struct posting_pictures_row {
    uint8_t event_id[POSTING_PICTURES_ID_BYTES];
    uint64_t order;
    uint8_t count;
    uint8_t used;
    uint8_t reserved[6];
    posting_pictures_image images[POSTING_PICTURES_PER_POST];
} posting_pictures_row;

typedef struct posting_pictures_book {
    posting_pictures_row rows[POSTING_PICTURES_ROWS];
    uint64_t next_order;
} posting_pictures_book;

typedef enum posting_pictures_use {
    POSTING_PICTURES_UNKNOWN = 0,
    POSTING_PICTURES_CLOSED = 1,
    POSTING_PICTURES_OPEN = 2
} posting_pictures_use;

typedef struct posting_pictures_held {
    uint8_t row[POSTING_PICTURES_ROWS];
} posting_pictures_held;

typedef struct posting_pictures_list {
    const void *images;
    uint32_t count;
    uint32_t reserved;
} posting_pictures_list;

_Static_assert(sizeof(posting_pictures_image) == POSTING_PICTURES_IMAGE_BYTES, "posting_pictures_image is 296 bytes");
_Static_assert(offsetof(posting_pictures_change, images) == 24, "a change starts with the 24 bytes of its event");
_Static_assert(sizeof(posting_pictures_row) == POSTING_PICTURES_ROW_BYTES, "posting_pictures_row is 1,216 bytes");
_Static_assert(sizeof(posting_pictures_book) == POSTING_PICTURES_BOOK_BYTES, "posting_pictures_book is 155,656 bytes");

__attribute__((warn_unused_result)) bool posting_pictures_address_valid(core_str_t address, size_t max_bytes);
__attribute__((warn_unused_result)) bool posting_pictures_under_base(core_str_t base, core_str_t address);
__attribute__((warn_unused_result)) posting_pictures_base_rc posting_pictures_take_base(char dest[POSTING_PICTURES_ADDRESS_MAX], uint16_t *dest_bytes,
                                                                                        const void *bytes, uint16_t len);

__attribute__((warn_unused_result)) posting_pictures_change posting_pictures_change_of(const void *event_24_bytes, const void *images, uint32_t bytes);
__attribute__((warn_unused_result)) bool posting_pictures_event_list_valid(const posting_pictures_change *change);
__attribute__((warn_unused_result)) posting_pictures_why posting_pictures_post_list_check(const posting_pictures_change *change);
__attribute__((warn_unused_result)) bool posting_pictures_change_under_base(const posting_pictures_change *change, core_str_t base);

__attribute__((warn_unused_result)) uint32_t posting_pictures_find(const posting_pictures_book *book, const uint8_t event_id[POSTING_PICTURES_ID_BYTES]);
__attribute__((warn_unused_result)) posting_pictures_list posting_pictures_of(const posting_pictures_book *book,
                                                                              const uint8_t event_id[POSTING_PICTURES_ID_BYTES]);
void posting_pictures_hold(const posting_pictures_book *book, const uint8_t event_id[POSTING_PICTURES_ID_BYTES], bool closed,
                           posting_pictures_held *held);
__attribute__((warn_unused_result)) posting_pictures_why posting_pictures_would_set(const posting_pictures_book *book, const posting_pictures_change *change,
                                                                                    const posting_pictures_held *held);
__attribute__((warn_unused_result)) posting_pictures_why posting_pictures_set(posting_pictures_book *book, const posting_pictures_change *change,
                                                                              const posting_pictures_held *held);

__attribute__((warn_unused_result)) size_t posting_pictures_name_bytes(const char slot[POSTING_PICTURES_NAME_BYTES]);
__attribute__((warn_unused_result)) core_str_t posting_pictures_pick(posting_pictures_list list, core_str_t name);
void posting_pictures_addresses(posting_pictures_list list, const char names[POSTING_PICTURES_NAMES_BYTES], uint8_t name_count,
                                core_str_t urls[POSTING_PICTURES_PER_POST]);
__attribute__((warn_unused_result)) bool posting_pictures_would_change(posting_pictures_list list, const char names[POSTING_PICTURES_NAMES_BYTES],
                                                                       uint8_t name_count, const posting_pictures_change *change);

#endif
