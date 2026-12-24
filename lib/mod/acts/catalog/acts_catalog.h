#ifndef LIB_MOD_ACTS_CATALOG_ACTS_CATALOG_H
#define LIB_MOD_ACTS_CATALOG_ACTS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { ACTS_DIGEST_BYTES = 32, ACTS_TEXT_MOST = 2048, ACTS_SEAL_MOST = 40, ACTS_SCOPE_MOST = 128, ACTS_OPEN_MOST = 64 };

enum { ACTS_TEXT_HELD_MOST = ACTS_TEXT_MOST + ACTS_SEAL_MOST };

enum { ACTS_PLAIN = 1, ACTS_SEALED = 2 };

enum {
    ACTS_RANDOM_BYTES = 32,
    ACTS_DEVICE_LEAST = 37,
    ACTS_DEVICE_MOST = 256,
    ACTS_CLIENT_MOST = 1024,
    ACTS_SIGNATURE_LEAST = 8,
    ACTS_SIGNATURE_MOST = 72
};

enum {
    ACTS_NEW_VERSION = 1,
    ACTS_KEY = 2,
    ACTS_MACHINE_IN = 3,
    ACTS_MACHINE_OUT = 4,
    ACTS_NEW_OWNER = 5,
    ACTS_NEW_PASSKEY = 6,
    ACTS_DELETE = 7,
    ACTS_STANDING_YES = 8,
    ACTS_MONEY_LIMIT = 9,
    ACTS_PAPER_OPENER = 10,
    ACTS_INTO_TEAM = 11
};

enum {
    ACTS_PART_QUESTIONS = 1,
    ACTS_PART_MONEY = 2,
    ACTS_PART_KEYS = 3,
    ACTS_PART_PEOPLE = 4,
    ACTS_PART_APPLICATION = 5
};

enum { ACTS_ASKER_PERSON = 1, ACTS_ASKER_AGENT = 2, ACTS_ASKER_MACHINE = 3 };

enum { ACTS_REFUSED = 1, ACTS_LATE = 2, ACTS_WITHDRAWN = 3, ACTS_DONE = 4, ACTS_FAILED = 5 };

typedef struct acts_asked {
    uint8_t subject_digest[ACTS_DIGEST_BYTES];
    int64_t until_us;
    uint64_t reference;
    uint32_t asker;
    uint32_t whose;
    uint16_t kind;
    uint16_t text_bytes;
    uint16_t scope_bytes;
    uint8_t asker_class;
    uint8_t asking_part;
    uint32_t seal_key;
    uint8_t text_held;
    uint8_t reserved[3];
} acts_asked;

typedef struct acts_agreed {
    uint64_t act;
    uint64_t reference;
    uint32_t person;
    uint32_t key;
    uint8_t random_bytes;
    uint8_t asking_part;
    uint16_t device_bytes;
    uint16_t client_bytes;
    uint16_t signature_bytes;
} acts_agreed;

typedef struct acts_ended {
    uint64_t act;
    uint64_t reference;
    uint32_t by_person;
    uint8_t how;
    uint8_t asking_part;
    uint8_t reserved[2];
} acts_ended;

typedef struct acts_open {
    uint64_t act;
    int64_t until_us;
    uint64_t reference;
    int64_t agreed_us;
    uint8_t subject_digest[ACTS_DIGEST_BYTES];
    uint32_t asker;
    uint32_t whose;
    uint32_t person;
    uint32_t seal_key;
    uint16_t kind;
    uint16_t text_bytes;
    uint8_t scope_bytes;
    uint8_t asker_class;
    uint8_t asking_part;
    uint8_t text_held;
    char text[ACTS_TEXT_HELD_MOST];
    char scope[ACTS_SCOPE_MOST];
} acts_open;

typedef struct acts_waiting {
    uint32_t count;
    uint32_t reserved;
    acts_open rows[ACTS_OPEN_MOST];
} acts_waiting;

_Static_assert(sizeof(acts_asked) == 72, "acts_asked is 72 bytes");
_Static_assert(offsetof(acts_asked, subject_digest) == 0, "acts_asked.subject_digest is at 0");
_Static_assert(offsetof(acts_asked, until_us) == 32, "acts_asked.until_us is at 32");
_Static_assert(offsetof(acts_asked, reference) == 40, "acts_asked.reference is at 40");
_Static_assert(offsetof(acts_asked, asker) == 48, "acts_asked.asker is at 48");
_Static_assert(offsetof(acts_asked, whose) == 52, "acts_asked.whose is at 52");
_Static_assert(offsetof(acts_asked, kind) == 56, "acts_asked.kind is at 56");
_Static_assert(offsetof(acts_asked, text_bytes) == 58, "acts_asked.text_bytes is at 58");
_Static_assert(offsetof(acts_asked, scope_bytes) == 60, "acts_asked.scope_bytes is at 60");
_Static_assert(offsetof(acts_asked, asker_class) == 62, "acts_asked.asker_class is at 62");
_Static_assert(offsetof(acts_asked, asking_part) == 63, "acts_asked.asking_part is at 63");
_Static_assert(offsetof(acts_asked, seal_key) == 64, "acts_asked.seal_key is at 64");
_Static_assert(offsetof(acts_asked, text_held) == 68, "acts_asked.text_held is at 68");
_Static_assert(offsetof(acts_asked, reserved) == 69, "acts_asked.reserved is at 69");

_Static_assert(sizeof(acts_agreed) == 32, "acts_agreed is 32 bytes");
_Static_assert(offsetof(acts_agreed, act) == 0, "acts_agreed.act is at 0");
_Static_assert(offsetof(acts_agreed, reference) == 8, "acts_agreed.reference is at 8");
_Static_assert(offsetof(acts_agreed, person) == 16, "acts_agreed.person is at 16");
_Static_assert(offsetof(acts_agreed, key) == 20, "acts_agreed.key is at 20");
_Static_assert(offsetof(acts_agreed, random_bytes) == 24, "acts_agreed.random_bytes is at 24");
_Static_assert(offsetof(acts_agreed, asking_part) == 25, "acts_agreed.asking_part is at 25");
_Static_assert(offsetof(acts_agreed, device_bytes) == 26, "acts_agreed.device_bytes is at 26");
_Static_assert(offsetof(acts_agreed, client_bytes) == 28, "acts_agreed.client_bytes is at 28");
_Static_assert(offsetof(acts_agreed, signature_bytes) == 30, "acts_agreed.signature_bytes is at 30");

_Static_assert(sizeof(acts_ended) == 24, "acts_ended is 24 bytes");
_Static_assert(offsetof(acts_ended, act) == 0, "acts_ended.act is at 0");
_Static_assert(offsetof(acts_ended, reference) == 8, "acts_ended.reference is at 8");
_Static_assert(offsetof(acts_ended, by_person) == 16, "acts_ended.by_person is at 16");
_Static_assert(offsetof(acts_ended, how) == 20, "acts_ended.how is at 20");
_Static_assert(offsetof(acts_ended, asking_part) == 21, "acts_ended.asking_part is at 21");
_Static_assert(offsetof(acts_ended, reserved) == 22, "acts_ended.reserved is at 22");

_Static_assert(sizeof(acts_open) == 2304, "acts_open is 2304 bytes");
_Static_assert(sizeof(acts_waiting) == 147464, "acts_waiting is 147464 bytes");

extern const ev_entry acts_asked_entry;
extern const ev_entry acts_agreed_entry;
extern const ev_entry acts_ended_entry;
extern const ev_catalog acts_library;

#endif
