#ifndef LIB_MOD_PRESS_CATALOG_PRESS_CATALOG_H
#define LIB_MOD_PRESS_CATALOG_PRESS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    PRESS_NUMBER_BYTES = 16,
    PRESS_SHOWN_BYTES = 32,
    PRESS_ASKED_BYTES = 96,
    PRESS_ANSWERED_BYTES = 32,
    PRESS_ASKED_RESERVED_BYTES = 2,
    PRESS_ANSWERED_RESERVED_BYTES = 6
};

enum {
    PRESS_ARGS_MAX = 65408,
    PRESS_ARGS_NOW_MAX = 4096,
    PRESS_STARTS_MAX = 1073741823,
    PRESS_CONN_STARTS_BIT = 32,
    PRESS_CONN_MARK_BIT = 62,
    PRESS_CONN_MARK = 2,
    PRESS_FAMILY_MAX = 1023,
    PRESS_ACTION_MAX = 1023
};

enum {
    PRESS_KIND_ASKED = 1,
    PRESS_KIND_AT_ONCE = 2
};

enum {
    PRESS_OUTCOME_DONE = 1,
    PRESS_OUTCOME_REFUSED = 2,
    PRESS_OUTCOME_NOT_KNOWN = 3,
    PRESS_OUTCOME_WAITS = 4
};

typedef struct press_asked {
    uint8_t number[PRESS_NUMBER_BYTES];
    uint8_t shown[PRESS_SHOWN_BYTES];
    uint64_t conn;
    uint64_t starts;
    uint64_t page;
    uint32_t person;
    uint32_t project;
    uint32_t args_bytes;
    uint16_t family;
    uint16_t action;
    uint8_t kind;
    uint8_t signin;
    uint8_t reserved[PRESS_ASKED_RESERVED_BYTES];
    uint32_t build;
} press_asked;

typedef struct press_answered {
    uint8_t number[PRESS_NUMBER_BYTES];
    uint64_t conn;
    uint8_t outcome;
    uint8_t reason;
    uint8_t reserved[PRESS_ANSWERED_RESERVED_BYTES];
} press_answered;

_Static_assert(sizeof(press_asked) == PRESS_ASKED_BYTES, "press_asked is 96 bytes");
_Static_assert(offsetof(press_asked, number) == 0, "press_asked.number is at 0");
_Static_assert(offsetof(press_asked, shown) == 16, "press_asked.shown is at 16");
_Static_assert(offsetof(press_asked, conn) == 48, "press_asked.conn is at 48");
_Static_assert(offsetof(press_asked, starts) == 56, "press_asked.starts is at 56");
_Static_assert(offsetof(press_asked, page) == 64, "press_asked.page is at 64");
_Static_assert(offsetof(press_asked, person) == 72, "press_asked.person is at 72");
_Static_assert(offsetof(press_asked, project) == 76, "press_asked.project is at 76");
_Static_assert(offsetof(press_asked, args_bytes) == 80, "press_asked.args_bytes is at 80");
_Static_assert(offsetof(press_asked, family) == 84, "press_asked.family is at 84");
_Static_assert(offsetof(press_asked, action) == 86, "press_asked.action is at 86");
_Static_assert(offsetof(press_asked, kind) == 88, "press_asked.kind is at 88");
_Static_assert(offsetof(press_asked, signin) == 89, "press_asked.signin is at 89");
_Static_assert(offsetof(press_asked, reserved) == 90, "press_asked.reserved is at 90");
_Static_assert(offsetof(press_asked, build) == 92, "press_asked.build is at 92");

_Static_assert(sizeof(press_answered) == PRESS_ANSWERED_BYTES, "press_answered is 32 bytes");
_Static_assert(offsetof(press_answered, number) == 0, "press_answered.number is at 0");
_Static_assert(offsetof(press_answered, conn) == 16, "press_answered.conn is at 16");
_Static_assert(offsetof(press_answered, outcome) == 24, "press_answered.outcome is at 24");
_Static_assert(offsetof(press_answered, reason) == 25, "press_answered.reason is at 25");
_Static_assert(offsetof(press_answered, reserved) == 26, "press_answered.reserved is at 26");

extern const ev_entry press_asked_entry;
extern const ev_entry press_answered_entry;
extern const ev_catalog press_library;

#endif
