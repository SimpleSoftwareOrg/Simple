#ifndef LIB_MOD_KEYRING_KEYRING_H
#define LIB_MOD_KEYRING_KEYRING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/keyring/catalog/keyring_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { KEYRING_SHORT_FORM_BYTES = 25, KEYRING_QUESTION_BYTES = 16, KEYRING_TEXT_BYTES = 512 };

typedef struct keyring_yes {
    acts_accepted accepted;
    uint64_t seq;
} keyring_yes;

typedef struct keyring_agreed {
    uint32_t count;
    uint32_t reserved;
    keyring_yes rows[ACTS_OPEN_MOST];
} keyring_agreed;

typedef struct keyring_run {
    uint64_t wanted_number;
    uint64_t locked_number;
    uint32_t wanted_openers;
    uint32_t tries;
    uint32_t wake_s;
    uint32_t leaving;
    uint8_t wanted_why;
    uint8_t reserved[7];
    uint64_t since_number[KEYRING_OPENERS_MOST];
    uint8_t left[KEYRING_OPENERS_MOST];
} keyring_run;

typedef struct keyring_choice {
    uint32_t copies_wanted;
    uint32_t alone;
} keyring_choice;

typedef struct keyring_state {
    keyring_keys keys;
    keyring_openers openers;
    keyring_waiting waiting;
    keyring_book book;
    keyring_agreed agreed;
    keyring_run run;
    keyring_choice choice;
} keyring_state;

typedef struct keyring_scratch {
    keyring_agreed agreed;
    keyring_run run;
    keyring_asked row;
    unsigned char question[KEYRING_QUESTION_BYTES + KEYRING_PUBLIC_MOST];
    char text[KEYRING_TEXT_BYTES];
} keyring_scratch;

typedef enum keyring_lock { KEYRING_LOCK_NOT_YET = 0, KEYRING_LOCK_WAITS, KEYRING_LOCK_DONE } keyring_lock;

typedef enum keyring_safety { KEYRING_NO_VALUE = 0, KEYRING_HERE_ONLY, KEYRING_COPIED, KEYRING_ALONE_BY_CHOICE, KEYRING_NOT_KNOWN } keyring_safety;

typedef enum keyring_door { KEYRING_DOOR_OPEN = 0, KEYRING_DOOR_FULL, KEYRING_DOOR_NO_NUMBER } keyring_door;

typedef enum keyring_start { KEYRING_START_SAME = 0, KEYRING_START_FOUND, KEYRING_START_MISSING } keyring_start;

_Static_assert(sizeof(keyring_yes) == 96, "a yes that waits is 96 bytes");
_Static_assert(sizeof(keyring_run) == 328, "the run is 328 bytes");
_Static_assert(sizeof(keyring_state) == sizeof(keyring_keys) + sizeof(keyring_openers) + sizeof(keyring_waiting) + sizeof(keyring_book) +
                                            sizeof(keyring_agreed) + sizeof(keyring_run) + sizeof(keyring_choice),
               "the state is its seven parts");

extern const ev_module keyring_module;
extern const clockwake_probe keyring_clock_probe;

__attribute__((warn_unused_result)) clockwake_need keyring_need(const keyring_agreed *agreed, int64_t time_us);
__attribute__((warn_unused_result)) clockwake_need keyring_need_view(const ev_view *view, int64_t time_us);

__attribute__((warn_unused_result)) bool keyring_short_form(const char *public_part, uint32_t public_bytes, char text[KEYRING_SHORT_FORM_BYTES]);
__attribute__((warn_unused_result)) bool keyring_out_digest(const keyring_opener *opener, uint8_t why, uint8_t digest[ACTS_DIGEST_BYTES]);
__attribute__((warn_unused_result)) keyring_lock keyring_lock_of(const keyring_openers *openers, const keyring_book *book, const keyring_run *run);
__attribute__((warn_unused_result)) keyring_door keyring_door_of(const keyring_openers *openers, const keyring_book *book, const keyring_run *run);
__attribute__((warn_unused_result)) const char *keyring_door_text(keyring_door door);
__attribute__((warn_unused_result)) keyring_safety keyring_safety_of(const keyring_key *key, const keyring_choice *choice);
__attribute__((warn_unused_result)) keyring_start keyring_at_start(const keyring_keys *keys, uint16_t key, uint32_t version_in_book);

#endif
