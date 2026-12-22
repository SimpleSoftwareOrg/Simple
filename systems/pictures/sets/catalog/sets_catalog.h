#ifndef SYSTEMS_PICTURES_SETS_CATALOG_SETS_CATALOG_H
#define SYSTEMS_PICTURES_SETS_CATALOG_SETS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/page/catalog/page_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    SETS_SCOPE = 1,
    SETS_ATTACHED = SETS_SCOPE * EV_SCOPE_KINDS + 0,
    SETS_OK_GIVEN = SETS_SCOPE * EV_SCOPE_KINDS + 1,
    SETS_OK_TAKEN_BACK = SETS_SCOPE * EV_SCOPE_KINDS + 2,
    SETS_NOTE_SET = SETS_SCOPE * EV_SCOPE_KINDS + 3,
    SETS_SIZE_WAIVED = SETS_SCOPE * EV_SCOPE_KINDS + 4,
    SETS_CLOCK_TICK = SETS_SCOPE * EV_SCOPE_KINDS + 5,
    SETS_CLOCK_WAKE = SETS_SCOPE * EV_SCOPE_KINDS + 6,
    SETS_PAGE_ASKED = SETS_SCOPE * EV_SCOPE_KINDS + 7,
    SETS_PAGE_ANSWERED = SETS_SCOPE * EV_SCOPE_KINDS + 8
};

enum { SETS_ENTRY_COUNT = 9, SETS_OWN_COUNT = 5, SETS_LIBRARY_COUNT = 2 };

enum {
    SETS_ATTACHED_BYTES = 128,
    SETS_OK_GIVEN_BYTES = 16,
    SETS_OK_RECORD_BYTES = 320,
    SETS_OK_TAKEN_BACK_BYTES = 8,
    SETS_NOTE_SET_BYTES = 24,
    SETS_SIZE_WAIVED_BYTES = 24
};

enum {
    SETS_SUBJECT_BYTES = 16,
    SETS_HASH_BYTES = 32,
    SETS_PICTURE_MAX = 1000000,
    SETS_SMALL_MAX = 40000,
    SETS_NOTE_MAX = 1120,
    SETS_OK_SETS_MAX = 64,
    SETS_OK_SIZES_MAX = 8,
    SETS_OK_HASHES_BYTES = SETS_OK_SIZES_MAX * SETS_HASH_BYTES
};

enum { SETS_OK_GIVEN_RESERVED = 7, SETS_OK_RECORD_RESERVED = 6 };

enum { SETS_SUBJECT_NIGHT = 1, SETS_SUBJECT_WEEK = 2, SETS_SUBJECT_MONTH = 3 };

enum { SETS_SOURCE_OWN = 1, SETS_SOURCE_MADE = 2 };

enum {
    SETS_SIZE_NONE = 0,
    SETS_SIZE_LANDSCAPE = 1,
    SETS_SIZE_LANDSCAPE_CLEAN = 2,
    SETS_SIZE_PORTRAIT = 3,
    SETS_SIZE_SQUARE = 4,
    SETS_SIZE_GOOGLE = 5,
    SETS_SIZE_STORY = 6,
    SETS_SIZE_BANNER = 7,
    SETS_SIZE_BANNER_WIDE = 8,
    SETS_SIZE_TALL = 9,
    SETS_SIZE_COVER = 10,
    SETS_SIZES = 10
};

typedef struct sets_size {
    uint8_t size;
    uint16_t width;
    uint16_t height;
    const char *website;
} sets_size;

typedef struct sets_attached {
    uint8_t subject[SETS_SUBJECT_BYTES];
    uint8_t inputs[SETS_HASH_BYTES];
    uint8_t hash[SETS_HASH_BYTES];
    uint8_t small[SETS_HASH_BYTES];
    uint32_t person;
    uint32_t bytes;
    uint32_t small_bytes;
    uint8_t subject_kind;
    uint8_t size;
    uint8_t source;
    uint8_t reserved;
} sets_attached;

typedef struct sets_ok_given {
    uint32_t number;
    uint32_t person;
    uint8_t set_count;
    uint8_t reserved[SETS_OK_GIVEN_RESERVED];
} sets_ok_given;

typedef struct sets_ok_record {
    uint8_t subject[SETS_SUBJECT_BYTES];
    uint8_t facts[SETS_HASH_BYTES];
    uint8_t hashes[SETS_OK_HASHES_BYTES];
    uint8_t subject_kind;
    uint8_t size_count;
    uint8_t sizes[SETS_OK_SIZES_MAX];
    uint8_t reserved[SETS_OK_RECORD_RESERVED];
} sets_ok_record;

typedef struct sets_ok_taken_back {
    uint32_t number;
    uint32_t person;
} sets_ok_taken_back;

typedef struct sets_note_set {
    uint8_t subject[SETS_SUBJECT_BYTES];
    uint32_t person;
    uint16_t text_bytes;
    uint8_t subject_kind;
    uint8_t reserved;
} sets_note_set;

typedef struct sets_size_waived {
    uint8_t subject[SETS_SUBJECT_BYTES];
    uint32_t person;
    uint8_t subject_kind;
    uint8_t size;
    uint8_t waived;
    uint8_t reserved;
} sets_size_waived;

_Static_assert(sizeof(sets_attached) == SETS_ATTACHED_BYTES, "sets_attached is 128 bytes");
_Static_assert(offsetof(sets_attached, subject) == 0, "sets_attached.subject is at 0");
_Static_assert(offsetof(sets_attached, inputs) == 16, "sets_attached.inputs is at 16");
_Static_assert(offsetof(sets_attached, hash) == 48, "sets_attached.hash is at 48");
_Static_assert(offsetof(sets_attached, small) == 80, "sets_attached.small is at 80");
_Static_assert(offsetof(sets_attached, person) == 112, "sets_attached.person is at 112");
_Static_assert(offsetof(sets_attached, bytes) == 116, "sets_attached.bytes is at 116");
_Static_assert(offsetof(sets_attached, small_bytes) == 120, "sets_attached.small_bytes is at 120");
_Static_assert(offsetof(sets_attached, subject_kind) == 124, "sets_attached.subject_kind is at 124");
_Static_assert(offsetof(sets_attached, size) == 125, "sets_attached.size is at 125");
_Static_assert(offsetof(sets_attached, source) == 126, "sets_attached.source is at 126");
_Static_assert(offsetof(sets_attached, reserved) == 127, "sets_attached.reserved is at 127");

_Static_assert(sizeof(sets_ok_given) == SETS_OK_GIVEN_BYTES, "sets_ok_given is 16 bytes");
_Static_assert(offsetof(sets_ok_given, number) == 0, "sets_ok_given.number is at 0");
_Static_assert(offsetof(sets_ok_given, person) == 4, "sets_ok_given.person is at 4");
_Static_assert(offsetof(sets_ok_given, set_count) == 8, "sets_ok_given.set_count is at 8");
_Static_assert(offsetof(sets_ok_given, reserved) == 9, "sets_ok_given.reserved is at 9");

_Static_assert(sizeof(sets_ok_record) == SETS_OK_RECORD_BYTES, "sets_ok_record is 320 bytes");
_Static_assert(offsetof(sets_ok_record, subject) == 0, "sets_ok_record.subject is at 0");
_Static_assert(offsetof(sets_ok_record, facts) == 16, "sets_ok_record.facts is at 16");
_Static_assert(offsetof(sets_ok_record, hashes) == 48, "sets_ok_record.hashes is at 48");
_Static_assert(offsetof(sets_ok_record, subject_kind) == 304, "sets_ok_record.subject_kind is at 304");
_Static_assert(offsetof(sets_ok_record, size_count) == 305, "sets_ok_record.size_count is at 305");
_Static_assert(offsetof(sets_ok_record, sizes) == 306, "sets_ok_record.sizes is at 306");
_Static_assert(offsetof(sets_ok_record, reserved) == 314, "sets_ok_record.reserved is at 314");

_Static_assert(sizeof(sets_ok_taken_back) == SETS_OK_TAKEN_BACK_BYTES, "sets_ok_taken_back is 8 bytes");
_Static_assert(offsetof(sets_ok_taken_back, number) == 0, "sets_ok_taken_back.number is at 0");
_Static_assert(offsetof(sets_ok_taken_back, person) == 4, "sets_ok_taken_back.person is at 4");

_Static_assert(sizeof(sets_note_set) == SETS_NOTE_SET_BYTES, "sets_note_set is 24 bytes");
_Static_assert(offsetof(sets_note_set, subject) == 0, "sets_note_set.subject is at 0");
_Static_assert(offsetof(sets_note_set, person) == 16, "sets_note_set.person is at 16");
_Static_assert(offsetof(sets_note_set, text_bytes) == 20, "sets_note_set.text_bytes is at 20");
_Static_assert(offsetof(sets_note_set, subject_kind) == 22, "sets_note_set.subject_kind is at 22");
_Static_assert(offsetof(sets_note_set, reserved) == 23, "sets_note_set.reserved is at 23");

_Static_assert(sizeof(sets_size_waived) == SETS_SIZE_WAIVED_BYTES, "sets_size_waived is 24 bytes");
_Static_assert(offsetof(sets_size_waived, subject) == 0, "sets_size_waived.subject is at 0");
_Static_assert(offsetof(sets_size_waived, person) == 16, "sets_size_waived.person is at 16");
_Static_assert(offsetof(sets_size_waived, subject_kind) == 20, "sets_size_waived.subject_kind is at 20");
_Static_assert(offsetof(sets_size_waived, size) == 21, "sets_size_waived.size is at 21");
_Static_assert(offsetof(sets_size_waived, waived) == 22, "sets_size_waived.waived is at 22");
_Static_assert(offsetof(sets_size_waived, reserved) == 23, "sets_size_waived.reserved is at 23");

extern const sets_size sets_sizes[SETS_SIZES];
extern const ev_entry sets_attached_entry;
extern const ev_entry sets_ok_given_entry;
extern const ev_entry sets_ok_taken_back_entry;
extern const ev_entry sets_note_set_entry;
extern const ev_entry sets_size_waived_entry;
extern const ev_catalog sets_catalog;

#endif
