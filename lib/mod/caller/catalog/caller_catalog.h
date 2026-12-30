#ifndef LIB_MOD_CALLER_CATALOG_CALLER_CATALOG_H
#define LIB_MOD_CALLER_CATALOG_CALLER_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { CALLER_ASK_BYTES = 16, CALLER_KNOWN_BYTES = 16, CALLER_GONE_BYTES = 8, CALLER_REFUSED_BYTES = 16 };

enum { CALLER_EMAIL_MAX = 254, CALLER_NAME_MAX = 64, CALLER_ASK_TAIL_MAX = 318 };

enum { CALLER_ASK_RESERVED_BYTES = 3, CALLER_REFUSED_RESERVED_BYTES = 5 };

enum { CALLER_BAD_EMAIL = 1, CALLER_FULL = 2, CALLER_NOT_ADDED = 3 };

enum { CALLER_ASK_SEALED_BYTES = 56, CALLER_KNOWN_SEALED_BYTES = 64, CALLER_REFUSED_SEALED_BYTES = 48 };

enum { CALLER_DIGEST_BYTES = 32, CALLER_START_PLACE = 32 };

enum { CALLER_SEAL_ADDS = 28, CALLER_ADDRESS_SEALED_MOST = 294, CALLER_NAME_SEALED_MOST = 168, CALLER_SEALED_TAIL_MAX = 462 };

enum { CALLER_KEY_OF_PERSON = 1, CALLER_KEY_OF_WAITING = 3 };

enum { CALLER_IS_PERSON = 1, CALLER_IS_READER = 2, CALLER_IS_CLAIMED = 3, CALLER_IS_PROGRAM = 4 };

enum { CALLER_OWNER_NOT_KNOWN = 0, CALLER_IS_NO_OWNER = 1, CALLER_IS_OWNER = 2 };

enum { CALLER_NO_OWNER_YET = 4, CALLER_INVITED = 5, CALLER_NOT_COMPARED = 6 };

typedef struct caller_ask {
    uint64_t conn;
    uint16_t email_bytes;
    uint16_t name_bytes;
    uint8_t reader;
    uint8_t reserved[CALLER_ASK_RESERVED_BYTES];
} caller_ask;

typedef struct caller_known {
    uint64_t conn;
    uint32_t person;
    uint16_t email_bytes;
    uint16_t reserved;
} caller_known;

typedef struct caller_gone {
    uint32_t person;
    uint32_t reserved;
} caller_gone;

typedef struct caller_refused {
    uint64_t conn;
    uint16_t email_bytes;
    uint8_t reason;
    uint8_t reserved[CALLER_REFUSED_RESERVED_BYTES];
} caller_refused;

typedef struct caller_ask_sealed {
    uint64_t conn;
    uint8_t address_digest[CALLER_DIGEST_BYTES];
    uint32_t waiting;
    uint16_t digest_key;
    uint16_t address_bytes;
    uint16_t name_bytes;
    uint8_t seal_version;
    uint8_t key_sort;
    uint8_t caller;
    uint8_t spare_byte;
    uint16_t spare;
} caller_ask_sealed;

typedef struct caller_known_sealed {
    uint64_t conn;
    uint8_t address_digest[CALLER_DIGEST_BYTES];
    uint32_t person;
    uint32_t waiting;
    uint16_t digest_key;
    uint16_t address_bytes;
    uint16_t name_bytes;
    uint8_t seal_version;
    uint8_t key_sort;
    uint8_t is_owner;
    uint8_t spare_byte;
    uint16_t spare_short;
    uint32_t waiting_free;
} caller_known_sealed;

typedef struct caller_refused_sealed {
    uint64_t conn;
    uint8_t address_digest[CALLER_DIGEST_BYTES];
    uint32_t waiting_free;
    uint16_t digest_key;
    uint8_t reason;
    uint8_t spare_byte;
} caller_refused_sealed;

_Static_assert(sizeof(caller_ask) == CALLER_ASK_BYTES, "caller_ask is 16 bytes");
_Static_assert(offsetof(caller_ask, conn) == 0, "caller_ask.conn is at 0");
_Static_assert(offsetof(caller_ask, email_bytes) == 8, "caller_ask.email_bytes is at 8");
_Static_assert(offsetof(caller_ask, name_bytes) == 10, "caller_ask.name_bytes is at 10");
_Static_assert(offsetof(caller_ask, reader) == 12, "caller_ask.reader is at 12");
_Static_assert(offsetof(caller_ask, reserved) == 13, "caller_ask.reserved is at 13");
_Static_assert(sizeof(((caller_ask *)0)->reserved) == CALLER_ASK_RESERVED_BYTES, "caller_ask.reserved is 3 bytes");

_Static_assert(sizeof(caller_known) == CALLER_KNOWN_BYTES, "caller_known is 16 bytes");
_Static_assert(offsetof(caller_known, conn) == 0, "caller_known.conn is at 0");
_Static_assert(offsetof(caller_known, person) == 8, "caller_known.person is at 8");
_Static_assert(offsetof(caller_known, email_bytes) == 12, "caller_known.email_bytes is at 12");
_Static_assert(offsetof(caller_known, reserved) == 14, "caller_known.reserved is at 14");

_Static_assert(sizeof(caller_gone) == CALLER_GONE_BYTES, "caller_gone is 8 bytes");
_Static_assert(offsetof(caller_gone, person) == 0, "caller_gone.person is at 0");
_Static_assert(offsetof(caller_gone, reserved) == 4, "caller_gone.reserved is at 4");

_Static_assert(sizeof(caller_refused) == CALLER_REFUSED_BYTES, "caller_refused is 16 bytes");
_Static_assert(offsetof(caller_refused, conn) == 0, "caller_refused.conn is at 0");
_Static_assert(offsetof(caller_refused, email_bytes) == 8, "caller_refused.email_bytes is at 8");
_Static_assert(offsetof(caller_refused, reason) == 10, "caller_refused.reason is at 10");
_Static_assert(offsetof(caller_refused, reserved) == 11, "caller_refused.reserved is at 11");
_Static_assert(sizeof(((caller_refused *)0)->reserved) == CALLER_REFUSED_RESERVED_BYTES, "caller_refused.reserved is 5 bytes");

_Static_assert(sizeof(caller_ask_sealed) == CALLER_ASK_SEALED_BYTES, "caller_ask_sealed is 56 bytes");
_Static_assert(offsetof(caller_ask_sealed, conn) == 0, "caller_ask_sealed.conn is at 0");
_Static_assert(offsetof(caller_ask_sealed, address_digest) == 8, "caller_ask_sealed.address_digest is at 8");
_Static_assert(offsetof(caller_ask_sealed, waiting) == 40, "caller_ask_sealed.waiting is at 40");
_Static_assert(offsetof(caller_ask_sealed, digest_key) == 44, "caller_ask_sealed.digest_key is at 44");
_Static_assert(offsetof(caller_ask_sealed, address_bytes) == 46, "caller_ask_sealed.address_bytes is at 46");
_Static_assert(offsetof(caller_ask_sealed, name_bytes) == 48, "caller_ask_sealed.name_bytes is at 48");
_Static_assert(offsetof(caller_ask_sealed, seal_version) == 50, "caller_ask_sealed.seal_version is at 50");
_Static_assert(offsetof(caller_ask_sealed, key_sort) == 51, "caller_ask_sealed.key_sort is at 51");
_Static_assert(offsetof(caller_ask_sealed, caller) == 52, "caller_ask_sealed.caller is at 52");
_Static_assert(offsetof(caller_ask_sealed, spare_byte) == 53, "caller_ask_sealed.spare_byte is at 53");
_Static_assert(offsetof(caller_ask_sealed, spare) == 54, "caller_ask_sealed.spare is at 54");
_Static_assert(sizeof(((caller_ask_sealed *)0)->address_digest) == CALLER_DIGEST_BYTES, "caller_ask_sealed.address_digest is 32 bytes");

_Static_assert(sizeof(caller_known_sealed) == CALLER_KNOWN_SEALED_BYTES, "caller_known_sealed is 64 bytes");
_Static_assert(offsetof(caller_known_sealed, conn) == 0, "caller_known_sealed.conn is at 0");
_Static_assert(offsetof(caller_known_sealed, address_digest) == 8, "caller_known_sealed.address_digest is at 8");
_Static_assert(offsetof(caller_known_sealed, person) == 40, "caller_known_sealed.person is at 40");
_Static_assert(offsetof(caller_known_sealed, waiting) == 44, "caller_known_sealed.waiting is at 44");
_Static_assert(offsetof(caller_known_sealed, digest_key) == 48, "caller_known_sealed.digest_key is at 48");
_Static_assert(offsetof(caller_known_sealed, address_bytes) == 50, "caller_known_sealed.address_bytes is at 50");
_Static_assert(offsetof(caller_known_sealed, name_bytes) == 52, "caller_known_sealed.name_bytes is at 52");
_Static_assert(offsetof(caller_known_sealed, seal_version) == 54, "caller_known_sealed.seal_version is at 54");
_Static_assert(offsetof(caller_known_sealed, key_sort) == 55, "caller_known_sealed.key_sort is at 55");
_Static_assert(offsetof(caller_known_sealed, is_owner) == 56, "caller_known_sealed.is_owner is at 56");
_Static_assert(offsetof(caller_known_sealed, spare_byte) == 57, "caller_known_sealed.spare_byte is at 57");
_Static_assert(offsetof(caller_known_sealed, spare_short) == 58, "caller_known_sealed.spare_short is at 58");
_Static_assert(offsetof(caller_known_sealed, waiting_free) == 60, "caller_known_sealed.waiting_free is at 60");
_Static_assert(sizeof(((caller_known_sealed *)0)->address_digest) == CALLER_DIGEST_BYTES, "caller_known_sealed.address_digest is 32 bytes");

_Static_assert(sizeof(caller_refused_sealed) == CALLER_REFUSED_SEALED_BYTES, "caller_refused_sealed is 48 bytes");
_Static_assert(offsetof(caller_refused_sealed, conn) == 0, "caller_refused_sealed.conn is at 0");
_Static_assert(offsetof(caller_refused_sealed, address_digest) == 8, "caller_refused_sealed.address_digest is at 8");
_Static_assert(offsetof(caller_refused_sealed, waiting_free) == 40, "caller_refused_sealed.waiting_free is at 40");
_Static_assert(offsetof(caller_refused_sealed, digest_key) == 44, "caller_refused_sealed.digest_key is at 44");
_Static_assert(offsetof(caller_refused_sealed, reason) == 46, "caller_refused_sealed.reason is at 46");
_Static_assert(offsetof(caller_refused_sealed, spare_byte) == 47, "caller_refused_sealed.spare_byte is at 47");
_Static_assert(sizeof(((caller_refused_sealed *)0)->address_digest) == CALLER_DIGEST_BYTES, "caller_refused_sealed.address_digest is 32 bytes");

extern const ev_entry caller_ask_entry;
extern const ev_entry caller_known_entry;
extern const ev_entry caller_gone_entry;
extern const ev_entry caller_refused_entry;
extern const ev_entry caller_ask_sealed_entry;
extern const ev_entry caller_known_sealed_entry;
extern const ev_entry caller_refused_sealed_entry;
extern const ev_catalog caller_library;

#endif
