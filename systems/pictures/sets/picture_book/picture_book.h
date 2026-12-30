#ifndef SYSTEMS_PICTURES_SETS_PICTURE_BOOK_PICTURE_BOOK_H
#define SYSTEMS_PICTURES_SETS_PICTURE_BOOK_PICTURE_BOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/pictures/sets/catalog/sets_catalog.h"

enum {
    PICTURE_BOOK_SETS = 192,
    PICTURE_BOOK_PLACES = 8,
    PICTURE_BOOK_NOTES = 64,
    PICTURE_BOOK_ENDS = 512,
    PICTURE_BOOK_ACTIONS = 32,
    PICTURE_BOOK_KEEP_DAYS = 90
};

enum {
    PICTURE_BOOK_PLACE_BYTES = 368,
    PICTURE_BOOK_SET_BYTES = 2984,
    PICTURE_BOOK_NOTE_BYTES = 1136,
    PICTURE_BOOK_BOOK_BYTES = 663072
};

typedef enum picture_book_look {
    PICTURE_BOOK_OK = 1,
    PICTURE_BOOK_MAKING = 2,
    PICTURE_BOOK_NEW = 3,
    PICTURE_BOOK_CHANGED = 4,
    PICTURE_BOOK_NONE = 5,
    PICTURE_BOOK_PROBLEM = 6
} picture_book_look;

typedef enum picture_book_verdict {
    PICTURE_BOOK_MAY_OK = 0,
    PICTURE_BOOK_OTHER_PICTURE = 1,
    PICTURE_BOOK_FACTS_CHANGED = 2,
    PICTURE_BOOK_BAD_RECORD = 3
} picture_book_verdict;

typedef enum picture_book_undo {
    PICTURE_BOOK_UNDO_OPEN = 0,
    PICTURE_BOOK_UNDO_DONE = 1,
    PICTURE_BOOK_UNDO_UNKNOWN = 2
} picture_book_undo;

typedef struct picture_book_picture {
    uint8_t hash[SETS_HASH_BYTES];
    uint8_t small[SETS_HASH_BYTES];
    uint8_t inputs[SETS_HASH_BYTES];
    int64_t time_us;
    uint32_t bytes;
    uint32_t small_bytes;
    uint32_t person;
    uint8_t source;
    uint8_t reserved[3];
} picture_book_picture;

typedef struct picture_book_earlier {
    uint8_t hash[SETS_HASH_BYTES];
    uint8_t small[SETS_HASH_BYTES];
    int64_t left_us;
    uint32_t bytes;
    uint32_t reserved;
} picture_book_earlier;

typedef struct picture_book_ok {
    uint8_t hash[SETS_HASH_BYTES];
    uint8_t facts[SETS_HASH_BYTES];
    int64_t time_us;
    uint32_t number;
    uint32_t person;
} picture_book_ok;

typedef struct picture_book_place {
    picture_book_picture current;
    picture_book_earlier earlier;
    picture_book_ok given;
    picture_book_ok given_before;
    uint8_t size;
    uint8_t waived;
    uint8_t reserved[6];
} picture_book_place;

typedef struct picture_book_set {
    uint8_t subject[SETS_SUBJECT_BYTES];
    picture_book_place places[PICTURE_BOOK_PLACES];
    int64_t end_s;
    int64_t end_us;
    uint8_t subject_kind;
    uint8_t end_known;
    uint8_t note;
    uint8_t reserved[5];
} picture_book_set;

typedef struct picture_book_note {
    int64_t time_us;
    uint32_t person;
    uint16_t text_bytes;
    uint8_t held;
    uint8_t reserved;
    char text[SETS_NOTE_MAX];
} picture_book_note;

typedef struct picture_book_end {
    uint8_t event_id[SETS_SUBJECT_BYTES];
    int64_t end_s;
    int64_t time_us;
} picture_book_end;

typedef struct picture_book_action {
    int64_t time_us;
    int64_t back_us;
    uint32_t number;
    uint32_t person;
    uint32_t back_person;
    uint8_t set_count;
    uint8_t taken_back;
    uint8_t reserved[2];
} picture_book_action;

typedef struct picture_book_counts {
    uint32_t malformed;
    uint32_t stale_sizes;
    uint32_t undo_refused;
    uint32_t sets_refused;
    uint32_t places_refused;
    uint32_t notes_refused;
    uint32_t ends_refused;
} picture_book_counts;

typedef struct picture_book_book {
    picture_book_set sets[PICTURE_BOOK_SETS];
    picture_book_note notes[PICTURE_BOOK_NOTES];
    picture_book_end ends[PICTURE_BOOK_ENDS];
    picture_book_action actions[PICTURE_BOOK_ACTIONS];
    uint32_t last_number;
    picture_book_counts counts;
} picture_book_book;

typedef struct picture_book_state {
    picture_book_book book;
} picture_book_state;

typedef struct picture_book_asked {
    uint8_t facts[SETS_HASH_BYTES];
    uint8_t inputs[SETS_HASH_BYTES];
    uint8_t making;
    uint8_t problem;
} picture_book_asked;

typedef struct picture_book_wanted {
    const uint8_t *sizes;
    const picture_book_asked *asked;
    uint32_t count;
} picture_book_wanted;

typedef struct picture_book_answer {
    picture_book_verdict verdict;
    uint8_t size;
} picture_book_answer;

typedef struct picture_book_subject {
    uint8_t kind;
    const uint8_t *bytes;
} picture_book_subject;

_Static_assert(sizeof(picture_book_picture) == 120, "a picture is 120 bytes");
_Static_assert(sizeof(picture_book_earlier) == 80, "an earlier picture is 80 bytes");
_Static_assert(sizeof(picture_book_ok) == 80, "an OK is 80 bytes");
_Static_assert(sizeof(picture_book_place) == PICTURE_BOOK_PLACE_BYTES, "a place is 368 bytes");
_Static_assert(sizeof(picture_book_set) == PICTURE_BOOK_SET_BYTES, "a set is 2,984 bytes");
_Static_assert(sizeof(picture_book_note) == PICTURE_BOOK_NOTE_BYTES, "a note is 1,136 bytes");
_Static_assert(sizeof(picture_book_end) == 32, "an end is 32 bytes");
_Static_assert(sizeof(picture_book_action) == 32, "an action is 32 bytes");
_Static_assert(sizeof(picture_book_book) == PICTURE_BOOK_BOOK_BYTES, "the picture book is 663,072 bytes");

extern const ev_module picture_book_module;

__attribute__((warn_unused_result)) const picture_book_set *picture_book_find(const picture_book_book *book, uint8_t kind, const uint8_t *subject);
__attribute__((warn_unused_result)) bool picture_book_has_room(const picture_book_book *book, uint8_t kind, const uint8_t *subject, int64_t now_us);
__attribute__((warn_unused_result)) const picture_book_place *picture_book_place_of(const picture_book_set *set, uint8_t size);
__attribute__((warn_unused_result)) const picture_book_note *picture_book_note_of(const picture_book_book *book, const picture_book_set *set);

__attribute__((warn_unused_result)) picture_book_look picture_book_picture_state(const picture_book_place *place, bool note, const picture_book_asked *asked);
__attribute__((warn_unused_result)) picture_book_look picture_book_set_state(const picture_book_set *set, const picture_book_wanted *wanted);

__attribute__((warn_unused_result)) picture_book_answer picture_book_may_ok(const picture_book_set *set, const sets_ok_record *record, const uint8_t *facts);
__attribute__((warn_unused_result)) uint32_t picture_book_next_number(const picture_book_book *book);
__attribute__((warn_unused_result)) picture_book_undo picture_book_undo_state(const picture_book_book *book, uint32_t number);
__attribute__((warn_unused_result)) const picture_book_set *picture_book_undo_next(const picture_book_book *book, uint32_t number,
                                                                                   const picture_book_set *after);

__attribute__((warn_unused_result)) bool picture_book_knows(const picture_book_book *book, const uint8_t *hash);
__attribute__((warn_unused_result)) bool picture_book_wants(const picture_book_book *book, const uint8_t *hash, int64_t now_us);

#endif
