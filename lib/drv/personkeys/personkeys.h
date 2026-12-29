#ifndef LIB_DRV_PERSONKEYS_PERSONKEYS_H
#define LIB_DRV_PERSONKEYS_PERSONKEYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/fmt/personseal/personseal.h"

enum {
    PERSONKEYS_SORTS = 3,
    PERSONKEYS_NUMBERS = 4096,
    PERSONKEYS_VERSIONS = 8,
    PERSONKEYS_DIGEST_KEYS = 2,
    PERSONKEYS_GONE_MOST = PERSONKEYS_SORTS * PERSONKEYS_NUMBERS,
    PERSONKEYS_ROWS = PERSONKEYS_GONE_MOST + 1,
    PERSONKEYS_ID_BYTES = 5,
    PERSONKEYS_WORDS_BYTES = 8,
    PERSONKEYS_KEPT_DAYS = 30
};

typedef enum {
    PERSONKEYS_OK = 0,
    PERSONKEYS_HELD,
    PERSONKEYS_ERASED,
    PERSONKEYS_WRONG_KEY,
    PERSONKEYS_DAMAGED,
    PERSONKEYS_E_ARG,
    PERSONKEYS_E_SHUT,
    PERSONKEYS_E_LENGTH,
    PERSONKEYS_E_ROOM,
    PERSONKEYS_E_FULL,
    PERSONKEYS_E_RANDOM,
    PERSONKEYS_E_CIPHER,
    PERSONKEYS_E_FILE,
    PERSONKEYS_E_ABSENT,
    PERSONKEYS_E_STORE,
    PERSONKEYS_E_LIST
} personkeys_rc;

typedef struct personkeys_config {
    ports_kfs_t dir;
    core_str_t file;
    ports_kfs_t list_dir;
    core_str_t list_file;
    ports_random_t random;
    bool may_begin;
} personkeys_config;

typedef struct personkeys_owner {
    uint32_t number;
    uint8_t sort;
} personkeys_owner;

typedef struct personkeys_mark {
    uint16_t number;
    uint8_t digest[PERSONSEAL_DIGEST_BYTES];
} personkeys_mark;

typedef struct personkeys_marks {
    size_t count;
    personkeys_mark mark[PERSONKEYS_DIGEST_KEYS];
} personkeys_marks;

typedef struct personkeys_head {
    uint8_t sum[32];
    uint8_t words[PERSONKEYS_WORDS_BYTES];
    uint8_t count[4];
    uint8_t last_waiting[4];
} personkeys_head;

typedef struct personkeys_digest_key {
    uint8_t number[2];
    uint8_t spare[6];
    uint8_t key[PERSONSEAL_KEY_BYTES];
} personkeys_digest_key;

typedef struct personkeys_row {
    uint8_t owner[PERSONKEYS_ID_BYTES];
    uint8_t versions;
    uint8_t day[2];
    uint8_t keys[PERSONKEYS_VERSIONS][PERSONSEAL_KEY_BYTES];
} personkeys_row;

typedef struct personkeys_gone {
    uint8_t owner[PERSONKEYS_ID_BYTES];
    uint8_t lives;
    uint8_t day[2];
} personkeys_gone;

typedef struct personkeys_book {
    personkeys_head head;
    personkeys_digest_key digests[PERSONKEYS_DIGEST_KEYS];
    personkeys_row rows[PERSONKEYS_ROWS];
} personkeys_book;

typedef struct personkeys_list {
    personkeys_head head;
    personkeys_gone rows[PERSONKEYS_GONE_MOST];
} personkeys_list;

typedef struct personkeys {
    personkeys_config config;
    size_t count;
    uint32_t erasures;
    uint32_t last_waiting;
    bool open;
    bool settled;
    personkeys_book book;
    personkeys_list list;
} personkeys;

__attribute__((warn_unused_result)) personkeys_rc personkeys_start(personkeys *store, const personkeys_config *config);
void personkeys_forget(personkeys *store);

__attribute__((warn_unused_result)) personkeys_rc personkeys_make(personkeys *store, personkeys_owner owner, uint64_t now_seconds);
__attribute__((warn_unused_result)) personkeys_rc personkeys_change(personkeys *store, personkeys_owner owner);
__attribute__((warn_unused_result)) personkeys_rc personkeys_destroy(personkeys *store, personkeys_owner owner, uint64_t now_seconds);
__attribute__((warn_unused_result)) uint32_t personkeys_erasures(const personkeys *store);

__attribute__((warn_unused_result)) personkeys_rc personkeys_seal(personkeys *store, personseal_label *label, core_str_t text, personseal_room *sealed);
__attribute__((warn_unused_result)) personkeys_rc personkeys_open(const personkeys *store, const personseal_label *label, core_str_t sealed,
                                                                  personseal_room *text);

__attribute__((warn_unused_result)) personkeys_rc personkeys_digests(personkeys *store, core_str_t address, personkeys_marks *marks);
__attribute__((warn_unused_result)) personkeys_rc personkeys_digest_begin(personkeys *store, uint32_t lowest);
__attribute__((warn_unused_result)) personkeys_rc personkeys_digest_end(personkeys *store);

_Static_assert(sizeof(personkeys_head) == 48, "a file begins with 48 bytes");
_Static_assert(sizeof(personkeys_digest_key) == 40, "a key of the digests has 40 bytes");
_Static_assert(sizeof(personkeys_row) == 264, "a row of the store has 264 bytes");
_Static_assert(sizeof(personkeys_gone) == 8, "a row of the list has 8 bytes");
_Static_assert(offsetof(personkeys_book, rows) == 128, "the rows of the store begin at 128");
_Static_assert(offsetof(personkeys_list, rows) == 48, "the rows of the list begin at 48");

#endif
