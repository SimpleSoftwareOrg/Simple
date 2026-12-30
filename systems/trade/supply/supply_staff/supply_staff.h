#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_STAFF_SUPPLY_STAFF_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_STAFF_SUPPLY_STAFF_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    SUPPLY_STAFF_EVENTS = 1024,
    SUPPLY_STAFF_ROWS = 8192,
    SUPPLY_STAFF_ID_BYTES = 16,
    SUPPLY_STAFF_UTC_OFFSET_S = 7200,
    SUPPLY_STAFF_MISSED_FROM = 10957,
    SUPPLY_STAFF_MISSED_BYTES = 4568,
    SUPPLY_STAFF_NOT_FOUND = 65535
};

typedef struct supply_staff_event {
    uint8_t identity[SUPPLY_STAFF_ID_BYTES];
    int64_t time_us;
    int32_t night;
    uint8_t removed;
    uint8_t rows_missed;
    uint8_t reserved[2];
} supply_staff_event;

typedef struct supply_staff_row {
    int64_t time_us;
    int32_t pay_cents;
    uint16_t event;
    uint8_t position;
    uint8_t slot;
    uint8_t dropped;
    uint8_t reserved[7];
} supply_staff_row;

typedef struct supply_staff_book {
    supply_staff_event events[SUPPLY_STAFF_EVENTS];
    supply_staff_row rows[SUPPLY_STAFF_ROWS];
    uint32_t event_count;
    uint32_t row_count;
    uint32_t unapplied;
    uint32_t reserved;
    uint8_t missed[SUPPLY_STAFF_MISSED_BYTES];
} supply_staff_book;

typedef struct supply_staff_state {
    supply_staff_book book;
} supply_staff_state;

typedef struct supply_staff_pay {
    int64_t cents;
    uint32_t shifts;
    uint32_t events;
    uint32_t no_pay;
    bool missed;
    uint8_t reserved[3];
} supply_staff_pay;

_Static_assert(sizeof(supply_staff_event) == 32, "a staff event is 32 bytes");
_Static_assert(sizeof(supply_staff_row) == 24, "a staff row is 24 bytes");
_Static_assert(sizeof(supply_staff_book) == 233960, "the staff book is 233,960 bytes");
_Static_assert(SUPPLY_STAFF_EVENTS < SUPPLY_STAFF_NOT_FOUND, "an event index fits below the not-found mark");

extern const ev_module supply_staff_module;

__attribute__((warn_unused_result)) supply_staff_pay supply_staff_pay_on(const supply_staff_book *book, int32_t night);

#endif
