#ifndef LIB_VIEW_LANDING_LANDING_SEATS_H
#define LIB_VIEW_LANDING_LANDING_SEATS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/landing/catalog/landing_catalog.h"

enum { INTAKE_CHANGES = 256, INTAKE_PAST = 1024, INTAKE_PROJECTS = 32, INTAKE_READERS = 2, INTAKE_AHEAD = 4, INTAKE_FAILURES_MOST = 3 };

enum { INTAKE_ASKS_IN_A_SILENCE = 1, INTAKE_ASKS_FOR_LATEST = 2 };

typedef enum { INTAKE_NO_OWNER = 0, INTAKE_OTHER_OWNER, INTAKE_AUTHOR_OWNS } intake_owner;

typedef enum { INTAKE_WENT_BACK = 1, INTAKE_HAS_LANDED } intake_end;

typedef struct intake_who {
    landing_key run;
    uint32_t person;
    uint32_t reserved;
} intake_who;

typedef struct intake_yes {
    intake_who readers[INTAKE_READERS];
    uint8_t reader_count;
    uint8_t owner;
    uint8_t class;
    uint8_t reserved[5];
} intake_yes;

typedef struct intake_offer {
    landing_key item;
    intake_who author;
    uint64_t word;
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint32_t change;
    uint32_t version;
    uint32_t project;
    uint8_t word_kind;
    uint8_t id_bytes;
    uint8_t reserved[2];
} intake_offer;

typedef struct intake_trial {
    uint64_t wanted;
    uint32_t wanted_on;
    uint32_t tried_on;
    uint32_t again_s;
    uint8_t result;
    uint8_t protected;
    uint8_t failures;
    uint8_t others_answer;
    uint8_t reserved[8];
} intake_trial;

typedef struct intake_goes {
    uint32_t person;
    uint8_t why;
    uint8_t refusal;
    uint8_t reserved[2];
} intake_goes;

typedef struct intake_change {
    intake_offer offer;
    intake_yes yes;
    intake_trial trial;
    intake_goes goes;
    uint32_t seat;
    uint8_t held_why;
    uint8_t lands;
    uint8_t seat_class;
    uint8_t alone;
} intake_change;

typedef struct intake_past {
    intake_offer offer;
    uint64_t stamp;
    uint8_t end;
    uint8_t reserved[7];
} intake_past;

typedef struct intake_latest {
    uint64_t open;
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint32_t project;
    uint32_t landing;
    uint8_t id_bytes;
    uint8_t asks_all;
    uint8_t rounds;
    uint8_t reserved;
    uint32_t asked_last;
    uint32_t ask_s;
    uint32_t reserved_more;
    uint64_t began;
} intake_latest;

typedef struct intake_word {
    intake_who who;
    uint64_t seq;
    uint32_t change;
    uint32_t version;
    uint8_t goes;
    uint8_t agrees;
    uint8_t owner;
    uint8_t class;
    uint8_t reserved[4];
} intake_word;

typedef struct intake_book {
    intake_word heard;
    uint32_t newest_change;
    uint32_t newest_seat;
    uint32_t wake_s;
    uint32_t reserved;
    intake_latest projects[INTAKE_PROJECTS];
    intake_change changes[INTAKE_CHANGES];
    intake_past past[INTAKE_PAST];
} intake_book;

typedef enum {
    INTAKE_MISSES_NOTHING = 0,
    INTAKE_MISSES_A_READER,
    INTAKE_MISSES_ANOTHER_READER,
    INTAKE_MISSES_AN_OWNER
} intake_misses;

__attribute__((warn_unused_result)) const intake_change *intake_find(const intake_book *book, uint32_t change);
__attribute__((warn_unused_result)) const intake_past *intake_find_past(const intake_book *book, uint32_t change);
__attribute__((warn_unused_result)) const intake_latest *intake_latest_of(const intake_book *book, uint32_t project);
__attribute__((warn_unused_result)) bool intake_may_land(const intake_book *book, uint32_t change);
__attribute__((warn_unused_result)) bool intake_is_open(const intake_book *book, const intake_change *row);
__attribute__((warn_unused_result)) uint32_t intake_landing_of(const intake_book *book, const intake_change *row);
__attribute__((warn_unused_result)) intake_misses intake_missing(const intake_change *row);
__attribute__((warn_unused_result)) bool intake_trial_counts(const intake_book *book, const intake_change *row);
__attribute__((warn_unused_result)) bool intake_fits(const intake_change *row);
__attribute__((warn_unused_result)) bool intake_may_join(const intake_book *book, const intake_change *row);
__attribute__((warn_unused_result)) uint32_t intake_unanswered(const intake_book *book, uint32_t project);
__attribute__((warn_unused_result)) bool intake_is_silent(const intake_book *book, uint32_t project);

_Static_assert(sizeof(intake_yes) == 56, "the yes of a change has no hidden bytes");
_Static_assert(sizeof(intake_offer) == 96, "an offer has no hidden bytes");
_Static_assert(sizeof(intake_trial) == 32, "a trial has no hidden bytes");
_Static_assert(sizeof(intake_goes) == 8, "a reason to go has no hidden bytes");
_Static_assert(sizeof(intake_change) == 200, "a change has no hidden bytes");
_Static_assert(sizeof(intake_past) == 112, "a past change has no hidden bytes");
_Static_assert(sizeof(intake_word) == 48, "a word of a person has no hidden bytes");
_Static_assert(sizeof(intake_latest) == 104, "a line has no hidden bytes");

#endif
