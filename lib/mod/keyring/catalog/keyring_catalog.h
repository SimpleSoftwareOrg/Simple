#ifndef LIB_MOD_KEYRING_CATALOG_KEYRING_CATALOG_H
#define LIB_MOD_KEYRING_CATALOG_KEYRING_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { KEYRING_NAME_MOST = 64, KEYRING_PUBLIC_MOST = 2560, KEYRING_DIGEST_BYTES = 32, KEYRING_FINGERPRINT_BYTES = 8 };

enum { KEYRING_SEAL_MOST = 40, KEYRING_NAME_HELD_MOST = KEYRING_NAME_MOST + KEYRING_SEAL_MOST };

enum { KEYRING_PLAIN = 1, KEYRING_SEALED = 2 };

enum { KEYRING_KEY_OF_INSTALLATION = 0 };

enum { KEYRING_KEYS_MOST = 64, KEYRING_PLACES_MOST = 16, KEYRING_VALUES_MOST = 16, KEYRING_OPENERS_MOST = 32, KEYRING_WAITING_MOST = 8 };

enum {
    KEYRING_SET = 1,
    KEYRING_BACK = 2,
    KEYRING_REMOVED = 3,
    KEYRING_RENEWED = 4,
    KEYRING_FOUND_AT_START = 5,
    KEYRING_MISSING_AT_START = 6
};

enum { KEYRING_KEY = 1, KEYRING_LOGIN = 2 };

enum { KEYRING_MACHINE = 1, KEYRING_PAPER = 2 };

enum { KEYRING_ASKER_PERSON = 1, KEYRING_ASKER_AGENT = 2, KEYRING_ASKER_MACHINE = 3 };

enum { KEYRING_GONE = 1, KEYRING_STOLEN = 2, KEYRING_REPLACED = 3 };

enum { KEYRING_LOCK_OPENER_IN = 1, KEYRING_LOCK_OPENER_OUT = 2, KEYRING_LOCK_OPENER_REPLACED = 3 };

enum {
    KEYRING_NO_PAPER = 1,
    KEYRING_NO_OWN_OPENER = 2,
    KEYRING_OLD_NUMBER = 3,
    KEYRING_PROGRAM_FAILED = 4,
    KEYRING_WRITE_FAILED = 5,
    KEYRING_CHECK_FAILED = 6
};

typedef struct keyring_key_changed {
    uint64_t act;
    uint8_t fingerprint[KEYRING_FINGERPRINT_BYTES];
    uint32_t person;
    uint32_t version;
    uint32_t whose;
    uint16_t key;
    uint8_t action;
    uint8_t form;
    uint16_t name_bytes;
    uint8_t name_held;
    uint8_t seal_version;
    uint32_t seal_key;
} keyring_key_changed;

typedef struct keyring_key_used {
    int64_t last_us;
    uint32_t times;
    uint32_t version;
    uint16_t key;
    uint16_t place;
    uint8_t reserved[4];
} keyring_key_used;

typedef struct keyring_key_stale {
    uint32_t version;
    uint16_t key;
    uint16_t opener;
    uint8_t why;
    uint8_t reserved[7];
} keyring_key_stale;

typedef struct keyring_opener_asked {
    uint32_t person;
    uint16_t machine;
    uint16_t replaces;
    uint16_t public_bytes;
    uint16_t name_bytes;
    uint8_t kind;
    uint8_t asker_class;
    uint8_t name_held;
    uint8_t seal_version;
    uint32_t seal_key;
    uint8_t reserved[4];
} keyring_opener_asked;

typedef struct keyring_opener_added {
    uint64_t act;
    uint32_t person;
    uint16_t opener;
    uint16_t machine;
    uint8_t kind;
    uint8_t name_held;
    uint8_t seal_version;
    uint8_t reserved;
    uint16_t public_bytes;
    uint16_t name_bytes;
    uint32_t seal_key;
    uint8_t spare[4];
} keyring_opener_added;

typedef struct keyring_opener_removed {
    uint64_t act;
    uint16_t opener;
    uint8_t why;
    uint8_t reserved[5];
} keyring_opener_removed;

typedef struct keyring_book_lock_wanted {
    uint64_t number;
    uint32_t openers;
    uint8_t why;
    uint8_t reserved[3];
} keyring_book_lock_wanted;

typedef struct keyring_book_locked {
    uint8_t digest[KEYRING_DIGEST_BYTES];
    uint64_t number;
    uint32_t bytes;
    uint32_t openers;
} keyring_book_locked;

typedef struct keyring_book_not_locked {
    uint64_t number;
    uint8_t reason;
    uint8_t reserved[7];
} keyring_book_not_locked;

typedef struct keyring_book_copied {
    uint8_t digest[KEYRING_DIGEST_BYTES];
    uint64_t number;
    uint16_t machine;
    uint8_t reserved[6];
} keyring_book_copied;

typedef struct keyring_use {
    int64_t last_us;
    uint32_t times;
    uint32_t version;
} keyring_use;

typedef struct keyring_book {
    uint64_t number;
    uint8_t digest[KEYRING_DIGEST_BYTES];
    uint32_t bytes;
    uint32_t openers;
    uint16_t machines[KEYRING_OPENERS_MOST];
    uint8_t machine_count;
    uint8_t reserved[7];
} keyring_book;

typedef struct keyring_value {
    uint8_t fingerprint[KEYRING_FINGERPRINT_BYTES];
    uint8_t stale;
} keyring_value;

typedef struct keyring_key {
    int64_t changed_us;
    uint64_t changed_seq;
    uint8_t fingerprint[KEYRING_FINGERPRINT_BYTES];
    uint32_t person;
    uint32_t version;
    uint32_t whose;
    uint32_t seal_key;
    uint16_t key;
    uint8_t name_bytes;
    uint8_t name_held;
    uint8_t seal_version;
    uint8_t form;
    uint8_t action;
    uint8_t stale;
    uint8_t copies;
    uint8_t in_book;
    uint8_t value_count;
    uint8_t forgotten;
    uint32_t newest;
    uint8_t forgotten_stale;
    uint8_t reserved[7];
    keyring_value values[KEYRING_VALUES_MOST];
    char name[KEYRING_NAME_HELD_MOST];
    keyring_use uses[KEYRING_PLACES_MOST];
} keyring_key;

typedef struct keyring_keys {
    uint32_t count;
    uint8_t taken_out;
    uint8_t reserved[3];
    keyring_key rows[KEYRING_KEYS_MOST];
    keyring_book book;
} keyring_keys;

typedef struct keyring_opener {
    int64_t added_us;
    uint64_t added_seq;
    uint32_t person;
    uint32_t seal_key;
    uint16_t opener;
    uint16_t machine;
    uint16_t public_bytes;
    uint8_t name_bytes;
    uint8_t name_held;
    uint8_t seal_version;
    uint8_t kind;
    uint8_t reserved[6];
    char public_part[KEYRING_PUBLIC_MOST];
    char name[KEYRING_NAME_HELD_MOST];
} keyring_opener;

typedef struct keyring_openers {
    uint32_t count;
    uint32_t reserved;
    keyring_opener rows[KEYRING_OPENERS_MOST];
} keyring_openers;

typedef struct keyring_asked {
    uint64_t asked;
    uint64_t act;
    uint32_t person;
    uint32_t seal_key;
    uint16_t machine;
    uint16_t replaces;
    uint16_t public_bytes;
    uint8_t name_bytes;
    uint8_t name_held;
    uint8_t seal_version;
    uint8_t kind;
    uint8_t asker_class;
    uint8_t reserved[5];
    char public_part[KEYRING_PUBLIC_MOST];
    char name[KEYRING_NAME_HELD_MOST];
} keyring_asked;

typedef struct keyring_waiting {
    uint32_t count;
    uint32_t reserved;
    keyring_asked rows[KEYRING_WAITING_MOST];
} keyring_waiting;

_Static_assert(sizeof(keyring_key_changed) == 40, "keyring_key_changed is 40 bytes");
_Static_assert(offsetof(keyring_key_changed, act) == 0, "keyring_key_changed.act is at 0");
_Static_assert(offsetof(keyring_key_changed, fingerprint) == 8, "keyring_key_changed.fingerprint is at 8");
_Static_assert(offsetof(keyring_key_changed, person) == 16, "keyring_key_changed.person is at 16");
_Static_assert(offsetof(keyring_key_changed, version) == 20, "keyring_key_changed.version is at 20");
_Static_assert(offsetof(keyring_key_changed, whose) == 24, "keyring_key_changed.whose is at 24");
_Static_assert(offsetof(keyring_key_changed, key) == 28, "keyring_key_changed.key is at 28");
_Static_assert(offsetof(keyring_key_changed, action) == 30, "keyring_key_changed.action is at 30");
_Static_assert(offsetof(keyring_key_changed, form) == 31, "keyring_key_changed.form is at 31");
_Static_assert(offsetof(keyring_key_changed, name_bytes) == 32, "keyring_key_changed.name_bytes is at 32");
_Static_assert(offsetof(keyring_key_changed, name_held) == 34, "keyring_key_changed.name_held is at 34");
_Static_assert(offsetof(keyring_key_changed, seal_version) == 35, "keyring_key_changed.seal_version is at 35");
_Static_assert(offsetof(keyring_key_changed, seal_key) == 36, "keyring_key_changed.seal_key is at 36");

_Static_assert(sizeof(keyring_key_used) == 24, "keyring_key_used is 24 bytes");
_Static_assert(offsetof(keyring_key_used, last_us) == 0, "keyring_key_used.last_us is at 0");
_Static_assert(offsetof(keyring_key_used, times) == 8, "keyring_key_used.times is at 8");
_Static_assert(offsetof(keyring_key_used, version) == 12, "keyring_key_used.version is at 12");
_Static_assert(offsetof(keyring_key_used, key) == 16, "keyring_key_used.key is at 16");
_Static_assert(offsetof(keyring_key_used, place) == 18, "keyring_key_used.place is at 18");
_Static_assert(offsetof(keyring_key_used, reserved) == 20, "keyring_key_used.reserved is at 20");

_Static_assert(sizeof(keyring_key_stale) == 16, "keyring_key_stale is 16 bytes");
_Static_assert(offsetof(keyring_key_stale, version) == 0, "keyring_key_stale.version is at 0");
_Static_assert(offsetof(keyring_key_stale, key) == 4, "keyring_key_stale.key is at 4");
_Static_assert(offsetof(keyring_key_stale, opener) == 6, "keyring_key_stale.opener is at 6");
_Static_assert(offsetof(keyring_key_stale, why) == 8, "keyring_key_stale.why is at 8");
_Static_assert(offsetof(keyring_key_stale, reserved) == 9, "keyring_key_stale.reserved is at 9");

_Static_assert(sizeof(keyring_opener_asked) == 24, "keyring_opener_asked is 24 bytes");
_Static_assert(offsetof(keyring_opener_asked, person) == 0, "keyring_opener_asked.person is at 0");
_Static_assert(offsetof(keyring_opener_asked, machine) == 4, "keyring_opener_asked.machine is at 4");
_Static_assert(offsetof(keyring_opener_asked, replaces) == 6, "keyring_opener_asked.replaces is at 6");
_Static_assert(offsetof(keyring_opener_asked, public_bytes) == 8, "keyring_opener_asked.public_bytes is at 8");
_Static_assert(offsetof(keyring_opener_asked, name_bytes) == 10, "keyring_opener_asked.name_bytes is at 10");
_Static_assert(offsetof(keyring_opener_asked, kind) == 12, "keyring_opener_asked.kind is at 12");
_Static_assert(offsetof(keyring_opener_asked, asker_class) == 13, "keyring_opener_asked.asker_class is at 13");
_Static_assert(offsetof(keyring_opener_asked, name_held) == 14, "keyring_opener_asked.name_held is at 14");
_Static_assert(offsetof(keyring_opener_asked, seal_version) == 15, "keyring_opener_asked.seal_version is at 15");
_Static_assert(offsetof(keyring_opener_asked, seal_key) == 16, "keyring_opener_asked.seal_key is at 16");
_Static_assert(offsetof(keyring_opener_asked, reserved) == 20, "keyring_opener_asked.reserved is at 20");

_Static_assert(sizeof(keyring_opener_added) == 32, "keyring_opener_added is 32 bytes");
_Static_assert(offsetof(keyring_opener_added, act) == 0, "keyring_opener_added.act is at 0");
_Static_assert(offsetof(keyring_opener_added, person) == 8, "keyring_opener_added.person is at 8");
_Static_assert(offsetof(keyring_opener_added, opener) == 12, "keyring_opener_added.opener is at 12");
_Static_assert(offsetof(keyring_opener_added, machine) == 14, "keyring_opener_added.machine is at 14");
_Static_assert(offsetof(keyring_opener_added, kind) == 16, "keyring_opener_added.kind is at 16");
_Static_assert(offsetof(keyring_opener_added, name_held) == 17, "keyring_opener_added.name_held is at 17");
_Static_assert(offsetof(keyring_opener_added, seal_version) == 18, "keyring_opener_added.seal_version is at 18");
_Static_assert(offsetof(keyring_opener_added, reserved) == 19, "keyring_opener_added.reserved is at 19");
_Static_assert(offsetof(keyring_opener_added, public_bytes) == 20, "keyring_opener_added.public_bytes is at 20");
_Static_assert(offsetof(keyring_opener_added, name_bytes) == 22, "keyring_opener_added.name_bytes is at 22");
_Static_assert(offsetof(keyring_opener_added, seal_key) == 24, "keyring_opener_added.seal_key is at 24");
_Static_assert(offsetof(keyring_opener_added, spare) == 28, "keyring_opener_added.spare is at 28");

_Static_assert(sizeof(keyring_opener_removed) == 16, "keyring_opener_removed is 16 bytes");
_Static_assert(offsetof(keyring_opener_removed, act) == 0, "keyring_opener_removed.act is at 0");
_Static_assert(offsetof(keyring_opener_removed, opener) == 8, "keyring_opener_removed.opener is at 8");
_Static_assert(offsetof(keyring_opener_removed, why) == 10, "keyring_opener_removed.why is at 10");
_Static_assert(offsetof(keyring_opener_removed, reserved) == 11, "keyring_opener_removed.reserved is at 11");

_Static_assert(sizeof(keyring_book_lock_wanted) == 16, "keyring_book_lock_wanted is 16 bytes");
_Static_assert(offsetof(keyring_book_lock_wanted, number) == 0, "keyring_book_lock_wanted.number is at 0");
_Static_assert(offsetof(keyring_book_lock_wanted, openers) == 8, "keyring_book_lock_wanted.openers is at 8");
_Static_assert(offsetof(keyring_book_lock_wanted, why) == 12, "keyring_book_lock_wanted.why is at 12");
_Static_assert(offsetof(keyring_book_lock_wanted, reserved) == 13, "keyring_book_lock_wanted.reserved is at 13");

_Static_assert(sizeof(keyring_book_locked) == 48, "keyring_book_locked is 48 bytes");
_Static_assert(offsetof(keyring_book_locked, digest) == 0, "keyring_book_locked.digest is at 0");
_Static_assert(offsetof(keyring_book_locked, number) == 32, "keyring_book_locked.number is at 32");
_Static_assert(offsetof(keyring_book_locked, bytes) == 40, "keyring_book_locked.bytes is at 40");
_Static_assert(offsetof(keyring_book_locked, openers) == 44, "keyring_book_locked.openers is at 44");

_Static_assert(sizeof(keyring_book_not_locked) == 16, "keyring_book_not_locked is 16 bytes");
_Static_assert(offsetof(keyring_book_not_locked, number) == 0, "keyring_book_not_locked.number is at 0");
_Static_assert(offsetof(keyring_book_not_locked, reason) == 8, "keyring_book_not_locked.reason is at 8");
_Static_assert(offsetof(keyring_book_not_locked, reserved) == 9, "keyring_book_not_locked.reserved is at 9");

_Static_assert(sizeof(keyring_book_copied) == 48, "keyring_book_copied is 48 bytes");
_Static_assert(offsetof(keyring_book_copied, digest) == 0, "keyring_book_copied.digest is at 0");
_Static_assert(offsetof(keyring_book_copied, number) == 32, "keyring_book_copied.number is at 32");
_Static_assert(offsetof(keyring_book_copied, machine) == 40, "keyring_book_copied.machine is at 40");
_Static_assert(offsetof(keyring_book_copied, reserved) == 42, "keyring_book_copied.reserved is at 42");

_Static_assert(sizeof(keyring_use) == 16, "keyring_use is 16 bytes");
_Static_assert(sizeof(keyring_value) == 9, "keyring_value is 9 bytes");
_Static_assert(sizeof(keyring_key) == 568, "keyring_key is 568 bytes");
_Static_assert(sizeof(keyring_keys) == 36480, "keyring_keys is 36480 bytes");
_Static_assert(sizeof(keyring_opener) == 2704, "keyring_opener is 2704 bytes");
_Static_assert(sizeof(keyring_openers) == 86536, "keyring_openers is 86536 bytes");
_Static_assert(sizeof(keyring_asked) == 2704, "keyring_asked is 2704 bytes");
_Static_assert(sizeof(keyring_waiting) == 21640, "keyring_waiting is 21640 bytes");
_Static_assert(sizeof(keyring_book) == 120, "keyring_book is 120 bytes");

extern const ev_entry keyring_key_changed_entry;
extern const ev_entry keyring_key_used_entry;
extern const ev_entry keyring_key_stale_entry;
extern const ev_entry keyring_opener_asked_entry;
extern const ev_entry keyring_opener_added_entry;
extern const ev_entry keyring_opener_removed_entry;
extern const ev_entry keyring_book_lock_wanted_entry;
extern const ev_entry keyring_book_locked_entry;
extern const ev_entry keyring_book_not_locked_entry;
extern const ev_entry keyring_book_copied_entry;
extern const ev_catalog keyring_library;

#endif
