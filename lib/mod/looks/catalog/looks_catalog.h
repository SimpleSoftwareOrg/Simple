#ifndef LIB_MOD_LOOKS_CATALOG_LOOKS_CATALOG_H
#define LIB_MOD_LOOKS_CATALOG_LOOKS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { LOOKS_KIND_MOST = EV_NO_KIND - 1 };

enum { LOOKS_ASKER_PERSON = 1, LOOKS_ASKER_AGENT = 2, LOOKS_ASKER_MACHINE = 3 };

enum { LOOKS_FIND = 1, LOOKS_COMPLAINT = 2, LOOKS_CHECK = 3 };

enum { LOOKS_OPENED = 1, LOOKS_SHAPE_ONLY = 2, LOOKS_REFUSED = 3 };

typedef struct looks_asked {
    uint64_t tap;
    uint64_t event;
    uint32_t person;
    uint16_t system;
    uint16_t kind;
    uint8_t why;
    uint8_t asker_class;
    uint8_t reserved[6];
} looks_asked;

typedef struct looks_noted {
    uint64_t asked;
    uint64_t tap;
    uint64_t event;
    uint32_t person;
    uint16_t system;
    uint16_t kind;
    uint8_t why;
    uint8_t answer;
    uint8_t reserved[6];
} looks_noted;

_Static_assert(sizeof(looks_asked) == 32, "looks_asked is 32 bytes");
_Static_assert(offsetof(looks_asked, tap) == 0, "looks_asked.tap is at 0");
_Static_assert(offsetof(looks_asked, event) == 8, "looks_asked.event is at 8");
_Static_assert(offsetof(looks_asked, person) == 16, "looks_asked.person is at 16");
_Static_assert(offsetof(looks_asked, system) == 20, "looks_asked.system is at 20");
_Static_assert(offsetof(looks_asked, kind) == 22, "looks_asked.kind is at 22");
_Static_assert(offsetof(looks_asked, why) == 24, "looks_asked.why is at 24");
_Static_assert(offsetof(looks_asked, asker_class) == 25, "looks_asked.asker_class is at 25");
_Static_assert(offsetof(looks_asked, reserved) == 26, "looks_asked.reserved is at 26");

_Static_assert(sizeof(looks_noted) == 40, "looks_noted is 40 bytes");
_Static_assert(offsetof(looks_noted, asked) == 0, "looks_noted.asked is at 0");
_Static_assert(offsetof(looks_noted, tap) == 8, "looks_noted.tap is at 8");
_Static_assert(offsetof(looks_noted, event) == 16, "looks_noted.event is at 16");
_Static_assert(offsetof(looks_noted, person) == 24, "looks_noted.person is at 24");
_Static_assert(offsetof(looks_noted, system) == 28, "looks_noted.system is at 28");
_Static_assert(offsetof(looks_noted, kind) == 30, "looks_noted.kind is at 30");
_Static_assert(offsetof(looks_noted, why) == 32, "looks_noted.why is at 32");
_Static_assert(offsetof(looks_noted, answer) == 33, "looks_noted.answer is at 33");
_Static_assert(offsetof(looks_noted, reserved) == 34, "looks_noted.reserved is at 34");

extern const ev_entry looks_asked_entry;
extern const ev_entry looks_noted_entry;
extern const ev_catalog looks_library;

#endif
