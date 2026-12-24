#ifndef LIB_MOD_PASSKEYS_CATALOG_PASSKEYS_CATALOG_H
#define LIB_MOD_PASSKEYS_CATALOG_PASSKEYS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    PASSKEYS_POINT_BYTES = 32,
    PASSKEYS_DIGEST_BYTES = 32,
    PASSKEYS_ID_LEAST = 16,
    PASSKEYS_ID_MOST = 1023,
    PASSKEYS_NAME_MOST = 40,
    PASSKEYS_SEAL_MOST = 40,
    PASSKEYS_NAME_HELD_MOST = PASSKEYS_NAME_MOST + PASSKEYS_SEAL_MOST
};

enum { PASSKEYS_PLAIN = 1, PASSKEYS_SEALED = 2 };

enum { PASSKEYS_KEYS_MOST = 512, PASSKEYS_KEYS_PER_PERSON = 8, PASSKEYS_SESSIONS_MOST = 512 };

enum { PASSKEYS_BY_CODE = 1, PASSKEYS_BY_INVITE = 2, PASSKEYS_BY_TOUCH = 3, PASSKEYS_BY_RESCUE = 4 };

enum { PASSKEYS_FOR_SIGN_IN = 1, PASSKEYS_FOR_ACT = 2 };

enum {
    PASSKEYS_BAD_DATA = 1,
    PASSKEYS_BAD_KEY = 2,
    PASSKEYS_BAD_PERSON = 3,
    PASSKEYS_BAD_TYPE = 4,
    PASSKEYS_BAD_CHALLENGE = 5,
    PASSKEYS_BAD_ORIGIN = 6,
    PASSKEYS_BAD_FRAME = 7,
    PASSKEYS_BAD_ADDRESS = 8,
    PASSKEYS_NOT_PRESENT = 9,
    PASSKEYS_NOT_VERIFIED = 10,
    PASSKEYS_BAD_BACKUP = 11,
    PASSKEYS_BAD_SIGNATURE = 12,
    PASSKEYS_BAD_COUNTER = 13
};

enum { PASSKEYS_REMOVED_BY_HAND = 1, PASSKEYS_REMOVED_BY_RESCUE = 2, PASSKEYS_REMOVED_WITH_PERSON = 3 };

enum { PASSKEYS_BROWSER = 1, PASSKEYS_WINDOW = 2 };

enum {
    PASSKEYS_SIGNED_OUT = 1,
    PASSKEYS_LATE = 2,
    PASSKEYS_ENDED_FROM_OTHER = 3,
    PASSKEYS_PUSHED_OUT = 4,
    PASSKEYS_KEY_GONE = 5,
    PASSKEYS_PERSON_GONE = 6
};

typedef struct passkeys_added {
    uint8_t point_x[PASSKEYS_POINT_BYTES];
    uint8_t point_y[PASSKEYS_POINT_BYTES];
    uint64_t act;
    uint32_t key;
    uint32_t person;
    uint32_t counter;
    uint16_t id_bytes;
    uint16_t name_bytes;
    uint8_t how;
    uint8_t flags;
    uint8_t name_held;
    uint8_t seal_version;
    uint8_t reserved[4];
} passkeys_added;

typedef struct passkeys_used {
    uint64_t act;
    uint32_t key;
    uint32_t person;
    uint32_t counter;
    uint8_t purpose;
    uint8_t flags;
    uint8_t reserved[2];
} passkeys_used;

typedef struct passkeys_refused {
    uint32_t key;
    uint32_t times;
    uint8_t reason;
    uint8_t purpose;
    uint8_t reserved[6];
} passkeys_refused;

typedef struct passkeys_removed {
    uint32_t key;
    uint32_t person;
    uint32_t by_person;
    uint8_t why;
    uint8_t reserved[3];
} passkeys_removed;

typedef struct passkeys_session_opened {
    int64_t until_us;
    uint32_t session;
    uint32_t person;
    uint32_t key;
    uint8_t kind;
    uint8_t reserved[3];
    uint8_t token_digest[PASSKEYS_DIGEST_BYTES];
} passkeys_session_opened;

typedef struct passkeys_session_kept {
    int64_t until_us;
    uint32_t session;
    uint8_t reserved[4];
} passkeys_session_kept;

typedef struct passkeys_session_ended {
    uint32_t session;
    uint8_t how;
    uint8_t reserved[3];
} passkeys_session_ended;

typedef struct passkeys_key {
    uint8_t point_x[PASSKEYS_POINT_BYTES];
    uint8_t point_y[PASSKEYS_POINT_BYTES];
    int64_t used_us;
    uint32_t key;
    uint32_t person;
    uint32_t counter;
    uint32_t refused;
    uint16_t id_bytes;
    uint8_t name_bytes;
    uint8_t name_held;
    uint8_t seal_version;
    uint8_t flags;
    uint16_t refused_day;
    uint8_t reserved;
    uint8_t key_id[PASSKEYS_ID_MOST];
    char name[PASSKEYS_NAME_HELD_MOST];
} passkeys_key;

typedef struct passkeys_keys {
    uint32_t count;
    uint32_t last;
    passkeys_key rows[PASSKEYS_KEYS_MOST];
} passkeys_keys;

typedef struct passkeys_session {
    int64_t until_us;
    uint32_t session;
    uint32_t person;
    uint32_t key;
    uint8_t kind;
    uint8_t reserved[3];
    uint8_t token_digest[PASSKEYS_DIGEST_BYTES];
} passkeys_session;

typedef struct passkeys_sessions {
    uint32_t count;
    uint32_t last;
    passkeys_session rows[PASSKEYS_SESSIONS_MOST];
} passkeys_sessions;

_Static_assert(sizeof(passkeys_added) == 96, "passkeys_added is 96 bytes");
_Static_assert(offsetof(passkeys_added, point_x) == 0, "passkeys_added.point_x is at 0");
_Static_assert(offsetof(passkeys_added, point_y) == 32, "passkeys_added.point_y is at 32");
_Static_assert(offsetof(passkeys_added, act) == 64, "passkeys_added.act is at 64");
_Static_assert(offsetof(passkeys_added, key) == 72, "passkeys_added.key is at 72");
_Static_assert(offsetof(passkeys_added, person) == 76, "passkeys_added.person is at 76");
_Static_assert(offsetof(passkeys_added, counter) == 80, "passkeys_added.counter is at 80");
_Static_assert(offsetof(passkeys_added, id_bytes) == 84, "passkeys_added.id_bytes is at 84");
_Static_assert(offsetof(passkeys_added, name_bytes) == 86, "passkeys_added.name_bytes is at 86");
_Static_assert(offsetof(passkeys_added, how) == 88, "passkeys_added.how is at 88");
_Static_assert(offsetof(passkeys_added, flags) == 89, "passkeys_added.flags is at 89");
_Static_assert(offsetof(passkeys_added, name_held) == 90, "passkeys_added.name_held is at 90");
_Static_assert(offsetof(passkeys_added, seal_version) == 91, "passkeys_added.seal_version is at 91");
_Static_assert(offsetof(passkeys_added, reserved) == 92, "passkeys_added.reserved is at 92");

_Static_assert(sizeof(passkeys_used) == 24, "passkeys_used is 24 bytes");
_Static_assert(offsetof(passkeys_used, act) == 0, "passkeys_used.act is at 0");
_Static_assert(offsetof(passkeys_used, key) == 8, "passkeys_used.key is at 8");
_Static_assert(offsetof(passkeys_used, person) == 12, "passkeys_used.person is at 12");
_Static_assert(offsetof(passkeys_used, counter) == 16, "passkeys_used.counter is at 16");
_Static_assert(offsetof(passkeys_used, purpose) == 20, "passkeys_used.purpose is at 20");
_Static_assert(offsetof(passkeys_used, flags) == 21, "passkeys_used.flags is at 21");
_Static_assert(offsetof(passkeys_used, reserved) == 22, "passkeys_used.reserved is at 22");

_Static_assert(sizeof(passkeys_refused) == 16, "passkeys_refused is 16 bytes");
_Static_assert(offsetof(passkeys_refused, key) == 0, "passkeys_refused.key is at 0");
_Static_assert(offsetof(passkeys_refused, times) == 4, "passkeys_refused.times is at 4");
_Static_assert(offsetof(passkeys_refused, reason) == 8, "passkeys_refused.reason is at 8");
_Static_assert(offsetof(passkeys_refused, purpose) == 9, "passkeys_refused.purpose is at 9");
_Static_assert(offsetof(passkeys_refused, reserved) == 10, "passkeys_refused.reserved is at 10");

_Static_assert(sizeof(passkeys_removed) == 16, "passkeys_removed is 16 bytes");
_Static_assert(offsetof(passkeys_removed, key) == 0, "passkeys_removed.key is at 0");
_Static_assert(offsetof(passkeys_removed, person) == 4, "passkeys_removed.person is at 4");
_Static_assert(offsetof(passkeys_removed, by_person) == 8, "passkeys_removed.by_person is at 8");
_Static_assert(offsetof(passkeys_removed, why) == 12, "passkeys_removed.why is at 12");
_Static_assert(offsetof(passkeys_removed, reserved) == 13, "passkeys_removed.reserved is at 13");

_Static_assert(sizeof(passkeys_session_opened) == 56, "passkeys_session_opened is 56 bytes");
_Static_assert(offsetof(passkeys_session_opened, until_us) == 0, "passkeys_session_opened.until_us is at 0");
_Static_assert(offsetof(passkeys_session_opened, session) == 8, "passkeys_session_opened.session is at 8");
_Static_assert(offsetof(passkeys_session_opened, person) == 12, "passkeys_session_opened.person is at 12");
_Static_assert(offsetof(passkeys_session_opened, key) == 16, "passkeys_session_opened.key is at 16");
_Static_assert(offsetof(passkeys_session_opened, kind) == 20, "passkeys_session_opened.kind is at 20");
_Static_assert(offsetof(passkeys_session_opened, reserved) == 21, "passkeys_session_opened.reserved is at 21");
_Static_assert(offsetof(passkeys_session_opened, token_digest) == 24, "passkeys_session_opened.token_digest is at 24");

_Static_assert(sizeof(passkeys_session_kept) == 16, "passkeys_session_kept is 16 bytes");
_Static_assert(offsetof(passkeys_session_kept, until_us) == 0, "passkeys_session_kept.until_us is at 0");
_Static_assert(offsetof(passkeys_session_kept, session) == 8, "passkeys_session_kept.session is at 8");
_Static_assert(offsetof(passkeys_session_kept, reserved) == 12, "passkeys_session_kept.reserved is at 12");

_Static_assert(sizeof(passkeys_session_ended) == 8, "passkeys_session_ended is 8 bytes");
_Static_assert(offsetof(passkeys_session_ended, session) == 0, "passkeys_session_ended.session is at 0");
_Static_assert(offsetof(passkeys_session_ended, how) == 4, "passkeys_session_ended.how is at 4");
_Static_assert(offsetof(passkeys_session_ended, reserved) == 5, "passkeys_session_ended.reserved is at 5");

_Static_assert(sizeof(passkeys_key) == 1200, "passkeys_key is 1200 bytes");
_Static_assert(sizeof(passkeys_keys) == 614408, "passkeys_keys is 614408 bytes");
_Static_assert(sizeof(passkeys_session) == 56, "passkeys_session is 56 bytes");
_Static_assert(sizeof(passkeys_sessions) == 28680, "passkeys_sessions is 28680 bytes");

extern const ev_entry passkeys_added_entry;
extern const ev_entry passkeys_used_entry;
extern const ev_entry passkeys_refused_entry;
extern const ev_entry passkeys_removed_entry;
extern const ev_entry passkeys_session_opened_entry;
extern const ev_entry passkeys_session_kept_entry;
extern const ev_entry passkeys_session_ended_entry;
extern const ev_catalog passkeys_library;

#endif
