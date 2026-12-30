#ifndef SYSTEMS_PICTURES_SHARED_NIGHTS_NIGHTS_H
#define SYSTEMS_PICTURES_SHARED_NIGHTS_NIGHTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    NIGHTS_COUNT = 128,
    NIGHTS_NAME = 56,
    NIGHTS_DJS = 1024,
    NIGHTS_IMAGES = 16,
    NIGHTS_OKS = 2,
    NIGHTS_LOST = 512,
    NIGHTS_ID_BYTES = 16,
    NIGHTS_HASH_BYTES = 32
};

enum { NIGHTS_IMAGE_BYTES = 33, NIGHTS_OK_BYTES = 1128, NIGHTS_NIGHT_BYTES = 3960, NIGHTS_BOOK_BYTES = 518280 };

enum { NIGHTS_FACTS_TEXT = 1098, NIGHTS_SCRATCH_BYTES = 1104 };

enum { NIGHTS_HAS_CORE = 1, NIGHTS_HAS_NAME = 2, NIGHTS_HAS_CONTENT = 4, NIGHTS_HAS_SERIES = 8, NIGHTS_HAS_IMAGES = 16, NIGHTS_HAS_OKS = 32 };

typedef struct nights_image {
    uint8_t hash[NIGHTS_HASH_BYTES];
    uint8_t size;
} nights_image;

typedef struct nights_ok {
    uint8_t facts[NIGHTS_HASH_BYTES];
    int64_t start_s;
    uint16_t djs_bytes;
    uint8_t name_bytes;
    uint8_t held;
    uint8_t reserved[4];
    char name[NIGHTS_NAME];
    char djs[NIGHTS_DJS];
} nights_ok;

typedef struct nights_night {
    uint8_t event_id[NIGHTS_ID_BYTES];
    int64_t start_s;
    int64_t end_s;
    uint32_t order;
    uint16_t djs_bytes;
    uint8_t parts;
    uint8_t name_bytes;
    uint8_t brand;
    uint8_t extra_brands;
    uint8_t status;
    uint8_t image_count;
    uint8_t missing;
    uint8_t reserved[3];
    uint8_t series_id[NIGHTS_ID_BYTES];
    uint8_t facts[NIGHTS_HASH_BYTES];
    char name[NIGHTS_NAME];
    nights_image images[NIGHTS_IMAGES];
    char djs[NIGHTS_DJS];
    nights_ok oks[NIGHTS_OKS];
} nights_night;

typedef struct nights_lost {
    uint8_t event_id[NIGHTS_ID_BYTES];
    uint8_t parts;
    uint8_t reserved[3];
} nights_lost;

typedef struct nights_book {
    nights_night nights[NIGHTS_COUNT];
    nights_lost lost[NIGHTS_LOST];
    int64_t newest_us;
    int64_t leap_us;
    int64_t tick_us;
    uint32_t next_order;
    uint32_t lost_next;
    uint32_t not_held;
    uint32_t parts_dropped;
    uint32_t unapplied;
    uint32_t displaced;
    uint32_t came_back;
    uint32_t reserved;
    uint8_t scratch[NIGHTS_SCRATCH_BYTES];
} nights_book;

typedef struct nights_state {
    nights_book book;
} nights_state;

_Static_assert(sizeof(nights_image) == NIGHTS_IMAGE_BYTES, "a website picture is 33 bytes");
_Static_assert(sizeof(nights_ok) == NIGHTS_OK_BYTES, "the facts of an OK are 1,128 bytes");
_Static_assert(sizeof(nights_night) == NIGHTS_NIGHT_BYTES, "a night is 3,960 bytes");
_Static_assert(sizeof(nights_lost) == 20, "a lost id is 20 bytes");
_Static_assert(sizeof(nights_book) == NIGHTS_BOOK_BYTES, "the nights book is 518,280 bytes");

extern const ev_module nights_module;

__attribute__((warn_unused_result)) const nights_night *nights_find(const nights_book *book, const uint8_t *event_id);
__attribute__((warn_unused_result)) const nights_night *nights_next(const nights_book *book, int64_t from_s, int64_t to_s, const nights_night *after);
__attribute__((warn_unused_result)) bool nights_facts(const nights_night *night, uint8_t *out);
__attribute__((warn_unused_result)) uint8_t nights_missing(const nights_night *night);
__attribute__((warn_unused_result)) const nights_ok *nights_ok_of(const nights_night *night, const uint8_t *facts);

#endif
