#ifndef LIB_RT_EVHOST_TESTS_PRESS_H
#define LIB_RT_EVHOST_TESTS_PRESS_H

#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum { PRESS = 0, SHELF = 1, PRESS_SYSTEMS = 2 };

enum {
    PRESS_NOTE = EV_SCOPE_KINDS + 0,
    PRESS_FACT = EV_SCOPE_KINDS + 1,
    PRESS_LOST = EV_SCOPE_KINDS + 2,
    SHELF_HEARD = EV_SCOPE_KINDS + 0,
    SHELF_NOTE = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    SHELF_FACT = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1
};

enum { PRESS_QUIET = 0, PRESS_TELL = 1, PRESS_REFUSE = 2 };

enum { SHELF_ROWS = 64 };

typedef struct press_fact {
    uint64_t value;
    uint64_t act;
} press_fact;

typedef struct press_number {
    uint64_t number;
} press_number;

typedef struct press_book {
    uint64_t refusals;
    uint64_t folded_cause;
    uint64_t refused_seq;
    uint64_t lost;
    uint64_t handled_cause;
} press_book;

typedef struct shelf_row {
    uint64_t kind;
    uint64_t seq;
    uint64_t source;
    uint64_t heard;
    int64_t time_us;
} shelf_row;

typedef struct shelf_book {
    uint64_t count;
    uint64_t kept_source;
    uint64_t kept_value;
    uint64_t refusals;
    shelf_row rows[SHELF_ROWS];
} shelf_book;

extern const ev_application press_unrouted_application;
extern const ev_application press_routed_application;
extern const ev_application press_history_application;

__attribute__((warn_unused_result)) const press_book *press_book_now(void);
__attribute__((warn_unused_result)) const shelf_book *press_shelf_now(void);
void press_books_clear(void);

#endif
