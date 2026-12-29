#ifndef SYSTEMS_HOUSE_CASES_CASES_MEDIA_CASES_MEDIA_H
#define SYSTEMS_HOUSE_CASES_CASES_MEDIA_CASES_MEDIA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/cases/catalog/cases_catalog.h"

enum { CASES_MEDIA_ITEMS = 8192, CASES_MEDIA_POOL_PARTS = 28672, CASES_MEDIA_BUCKETS = 16384 };

enum { CASES_MEDIA_ITEM_BYTES = 40, CASES_MEDIA_BOOK_BYTES = 1540112 };

enum { CASES_MEDIA_UPLOADS = 16, CASES_MEDIA_PERMITS = 32, CASES_MEDIA_DESK_BYTES = 1552 };

enum { CASES_MEDIA_PERMIT_MS = 900000, CASES_MEDIA_UPLOAD_MS = 3600000 };

enum { CASES_MEDIA_PERSON_UPLOADS = 4, CASES_MEDIA_ID_TRIES = 16 };

enum { CASES_MEDIA_UNKNOWN = 0, CASES_MEDIA_USED = 1, CASES_MEDIA_ERASED = 2 };

typedef struct cases_media_item {
    int64_t stored_us;
    uint64_t bytes;
    uint32_t media;
    uint32_t owner;
    uint32_t editor;
    uint32_t first;
    uint8_t owner_kind;
    uint8_t scope;
    uint8_t type;
    uint8_t parts;
    uint8_t erased;
    uint8_t reserved[3];
} cases_media_item;

typedef struct cases_media_book {
    uint32_t count;
    uint32_t parts;
    uint32_t dropped;
    uint32_t reserved;
    cases_media_item items[CASES_MEDIA_ITEMS];
    cases_media_part hashes[CASES_MEDIA_POOL_PARTS];
    uint32_t item_of[CASES_MEDIA_POOL_PARTS];
    uint32_t next[CASES_MEDIA_POOL_PARTS];
    uint32_t heads[CASES_MEDIA_BUCKETS];
} cases_media_book;

typedef struct cases_media_upload {
    int64_t opened_us;
    uint64_t bytes;
    uint32_t upload;
    uint32_t owner;
    uint32_t person;
    uint8_t owner_kind;
    uint8_t scope;
    uint8_t kind;
    uint8_t parts;
} cases_media_upload;

typedef struct cases_media_permit {
    uint64_t conn;
    int64_t from_us;
    uint32_t person;
    uint32_t media;
    uint8_t act;
    uint8_t cut;
    uint8_t reserved[6];
} cases_media_permit;

typedef struct cases_media_desk {
    uint64_t starts;
    uint32_t dropped;
    uint32_t reserved;
    cases_media_upload uploads[CASES_MEDIA_UPLOADS];
    cases_media_permit permits[CASES_MEDIA_PERMITS];
} cases_media_desk;

typedef struct cases_media_state {
    cases_media_book book;
    cases_media_desk desk;
} cases_media_state;

_Static_assert(sizeof(cases_media_item) == CASES_MEDIA_ITEM_BYTES, "a media item is 40 bytes");
_Static_assert(sizeof(cases_media_book) == CASES_MEDIA_BOOK_BYTES, "cases.media is 1,540,112 bytes");

_Static_assert(sizeof(cases_media_upload) == 32, "an open upload is 32 bytes");
_Static_assert(sizeof(cases_media_permit) == 32, "a permit is 32 bytes");
_Static_assert(sizeof(cases_media_desk) == CASES_MEDIA_DESK_BYTES, "cases.desk is 1,552 bytes");

extern const ev_module cases_media_module;

__attribute__((warn_unused_result)) const cases_media_item *cases_media_find(const cases_media_book *book, uint32_t media);
__attribute__((warn_unused_result)) const cases_media_part *cases_media_parts(const cases_media_book *book, const cases_media_item *item);
__attribute__((warn_unused_result)) bool cases_media_room(const cases_media_book *book, uint32_t items, uint32_t parts);
__attribute__((warn_unused_result)) uint32_t cases_media_fate(const cases_media_book *book, const uint8_t hash[CASES_HASH_BYTES]);
__attribute__((warn_unused_result)) const cases_media_upload *cases_media_upload_of(const cases_media_desk *desk, uint32_t upload);
__attribute__((warn_unused_result)) bool cases_media_upload_ended(const cases_media_upload *open, int64_t now_us);
__attribute__((warn_unused_result)) uint32_t cases_media_uploads_of(const cases_media_desk *desk, uint32_t person, int64_t now_us);
__attribute__((warn_unused_result)) uint32_t cases_media_uploads_left(const cases_media_desk *desk, int64_t now_us);
__attribute__((warn_unused_result)) uint32_t cases_media_parts_waiting(const cases_media_desk *desk, int64_t now_us);
__attribute__((warn_unused_result)) uint32_t cases_media_permits_left(const cases_media_desk *desk, int64_t now_us);
__attribute__((warn_unused_result)) bool cases_media_permits_held(const cases_media_desk *desk);
__attribute__((warn_unused_result)) uint32_t cases_media_new_number(const cases_media_book *book, const cases_media_desk *desk, uint64_t seed);

#endif
