#ifndef LIB_MOD_SWITCHES_CATALOG_SWITCHES_CATALOG_H
#define LIB_MOD_SWITCHES_CATALOG_SWITCHES_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    SWITCHES_MOST = 128,
    SWITCHES_NAME_MOST = 48,
    SWITCHES_ABOUT_MOST = 160,
    SWITCHES_PROPERTY_LAST = 3,
    SWITCHES_ROW_BYTES = 216,
    SWITCHES_DECLARED_BYTES = 8,
    SWITCHES_SET_BYTES = 40
};

enum { SWITCHES_STARTS_OFF = 1, SWITCHES_STARTS_ON = 2 };

enum { SWITCHES_OFF = 1, SWITCHES_ONE_PERSON = 2, SWITCHES_ONE_PROPERTY = 3, SWITCHES_SHARE = 4, SWITCHES_ALL = 5 };

typedef struct switches_row {
    char name[SWITCHES_NAME_MOST];
    char about[SWITCHES_ABOUT_MOST];
    uint16_t name_bytes;
    uint16_t about_bytes;
    uint8_t starts;
    uint8_t spare_byte;
    uint16_t spare_code;
} switches_row;

typedef struct switches_declared {
    uint16_t count;
    uint16_t spare_code;
    uint32_t spare_number;
} switches_declared;

typedef struct switches_set {
    uint64_t question;
    uint64_t customer;
    uint32_t set_by;
    uint32_t value;
    uint8_t state;
    uint8_t property;
    uint16_t name_bytes;
    uint32_t after_order;
    uint16_t reason;
    uint16_t spare_code;
    uint32_t spare_number;
} switches_set;

_Static_assert(sizeof(switches_row) == SWITCHES_ROW_BYTES, "switches_row is 216 bytes");
_Static_assert(offsetof(switches_row, about) == 48, "switches_row.about is at 48");
_Static_assert(offsetof(switches_row, name_bytes) == 208, "switches_row.name_bytes is at 208");
_Static_assert(offsetof(switches_row, about_bytes) == 210, "switches_row.about_bytes is at 210");
_Static_assert(offsetof(switches_row, starts) == 212, "switches_row.starts is at 212");
_Static_assert(offsetof(switches_row, spare_byte) == 213, "switches_row.spare_byte is at 213");
_Static_assert(offsetof(switches_row, spare_code) == 214, "switches_row.spare_code is at 214");
_Static_assert(sizeof(switches_declared) == SWITCHES_DECLARED_BYTES, "switches_declared is 8 bytes");
_Static_assert(offsetof(switches_declared, spare_code) == 2, "switches_declared.spare_code is at 2");
_Static_assert(offsetof(switches_declared, spare_number) == 4, "switches_declared.spare_number is at 4");
_Static_assert(sizeof(switches_set) == SWITCHES_SET_BYTES, "switches_set is 40 bytes");
_Static_assert(offsetof(switches_set, customer) == 8, "switches_set.customer is at 8");
_Static_assert(offsetof(switches_set, set_by) == 16, "switches_set.set_by is at 16");
_Static_assert(offsetof(switches_set, value) == 20, "switches_set.value is at 20");
_Static_assert(offsetof(switches_set, state) == 24, "switches_set.state is at 24");
_Static_assert(offsetof(switches_set, property) == 25, "switches_set.property is at 25");
_Static_assert(offsetof(switches_set, name_bytes) == 26, "switches_set.name_bytes is at 26");
_Static_assert(offsetof(switches_set, after_order) == 28, "switches_set.after_order is at 28");
_Static_assert(offsetof(switches_set, reason) == 32, "switches_set.reason is at 32");
_Static_assert(offsetof(switches_set, spare_code) == 34, "switches_set.spare_code is at 34");
_Static_assert(offsetof(switches_set, spare_number) == 36, "switches_set.spare_number is at 36");

extern const ev_entry switches_declared_entry;
extern const ev_entry switches_set_entry;
extern const ev_catalog switches_library;

#endif
