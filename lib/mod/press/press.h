#ifndef LIB_MOD_PRESS_PRESS_H
#define LIB_MOD_PRESS_PRESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/press/catalog/press_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    PRESS_BOOK_MAX = 256,
    PRESS_OPEN_MAX = 64,
    PRESS_TABLE_MAX = 256,
    PRESS_REQUEST_SLOT_FIRST = 4,
    PRESS_DEFAULT_TIMEOUT_S = 60,
    PRESS_MARK_BYTES = 16,
    PRESS_ROW_RESERVED_BYTES = 1,
    PRESS_ROW_TAIL_BYTES = 4,
    PRESS_ROW_ARGS_BYTES = 256,
    PRESS_TOLD_BYTES = 200,
    PRESS_TOLD_ROOM = 4352
};

typedef enum press_status {
    PRESS_STATUS_UNKNOWN = 0,
    PRESS_STATUS_DONE = 1,
    PRESS_STATUS_REFUSED = 2,
    PRESS_STATUS_NOT_KNOWN = 3,
    PRESS_STATUS_WAITS = 4,
    PRESS_STATUS_OPEN = 5
} press_status;

typedef struct press_rule {
    call_address address;
    uint16_t family;
    uint16_t action;
    uint16_t tool;
    uint8_t at_once;
    uint8_t reserved;
} press_rule;

typedef struct press_settings {
    uint32_t row_count;
    uint32_t book_cap;
    uint32_t open_cap;
    uint32_t timeout_s;
    press_rule rows[PRESS_TABLE_MAX];
} press_settings;

typedef struct press_wanted {
    const uint8_t *number;
    const uint8_t *shown;
    const unsigned char *args;
    uint32_t args_bytes;
    uint32_t person;
    uint16_t family;
    uint16_t action;
} press_wanted;

typedef struct press_row {
    uint8_t number[PRESS_NUMBER_BYTES];
    uint8_t mark[PRESS_MARK_BYTES];
    uint64_t conn;
    uint64_t born;
    uint32_t person;
    uint32_t end_s;
    uint16_t family;
    uint16_t action;
    uint8_t outcome;
    uint8_t args_left_out;
    uint8_t told_cut;
    uint8_t reserved[PRESS_ROW_RESERVED_BYTES];
    uint16_t args_bytes;
    uint16_t told_bytes;
    unsigned char args[PRESS_ROW_ARGS_BYTES];
    char told[PRESS_TOLD_BYTES];
    uint8_t tail_reserved[PRESS_ROW_TAIL_BYTES];
} press_row;

typedef struct press_book {
    uint64_t next_order;
    uint32_t open_count;
    uint32_t used_count;
    uint32_t book_cap;
    uint32_t open_cap;
    uint32_t timeout_s;
    uint32_t wake_s;
    press_row rows[PRESS_BOOK_MAX];
    char told_room[PRESS_TOLD_ROOM];
} press_book;

typedef struct press_state {
    press_settings settings;
    press_book book;
} press_state;

_Static_assert(PRESS_OPEN_MAX == EV_MAX_MOST, "open cap matches EV_MAX_MOST");
_Static_assert(PRESS_OPEN_MAX <= PRESS_BOOK_MAX, "open cap fits inside book cap");
_Static_assert(sizeof(press_rule) == 12, "press_rule is 12 bytes");
_Static_assert(sizeof(press_settings) == 3088, "press_settings is 3088 bytes");
_Static_assert(sizeof(press_row) == 528, "press_row is 528 bytes");
_Static_assert(offsetof(press_row, conn) == 32, "press_row.conn is at 32");
_Static_assert(offsetof(press_row, born) == 40, "press_row.born is at 40");
_Static_assert(offsetof(press_row, person) == 48, "press_row.person is at 48");
_Static_assert(offsetof(press_row, end_s) == 52, "press_row.end_s is at 52");
_Static_assert(offsetof(press_row, outcome) == 60, "press_row.outcome is at 60");
_Static_assert(offsetof(press_row, args) == 68, "press_row.args is at 68");
_Static_assert(offsetof(press_row, told) == 324, "press_row.told is at 324");
_Static_assert(sizeof(press_book) == 139552, "press_book is 139552 bytes");
_Static_assert(sizeof(press_state) == 142640, "press_state is 142640 bytes");

__attribute__((warn_unused_result)) bool press_settings_init(press_settings *settings, uint32_t book_cap, uint32_t open_cap, uint32_t timeout_s);
__attribute__((warn_unused_result)) bool press_settings_add(press_settings *settings, const press_rule *rule);
__attribute__((warn_unused_result)) bool press_state_init(press_state *state, const press_settings *settings);
__attribute__((warn_unused_result)) bool press_conn_valid(uint64_t conn, uint64_t starts);
__attribute__((warn_unused_result)) clockwake_need press_need(const press_book *book, int64_t time_us);
__attribute__((warn_unused_result)) bool press_has_room(const press_book *book);
__attribute__((warn_unused_result)) bool press_person_waits(const press_book *book, uint32_t person);
__attribute__((warn_unused_result)) press_status press_lookup(const press_book *book, const press_wanted *wanted);
__attribute__((warn_unused_result)) press_status press_was(const press_book *book, const uint8_t number[PRESS_NUMBER_BYTES], uint32_t person,
                                                           const press_row **row);
__attribute__((warn_unused_result)) const char *press_full_message(void);

extern const ev_module press_module;
extern const clockwake_probe press_clock_probe;

#endif
