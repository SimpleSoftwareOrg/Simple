#ifndef SYSTEMS_FACTORY_CREW_WORK_ACCOUNTS_ACCOUNTS_H
#define SYSTEMS_FACTORY_CREW_WORK_ACCOUNTS_ACCOUNTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_crew/work/catalog/crew_work_catalog.h"

enum {
    ACCOUNTS_MOST = 64,
    ACCOUNTS_LOANS = 256,
    ACCOUNTS_BINDINGS = 256,
    ACCOUNTS_VENDORS = 16,
    ACCOUNTS_GOALS = 256,
    ACCOUNTS_FACTORY_OWNERS = 8
};

enum { ACCOUNTS_GOAL_AT_START = CREW_WHOLE_MILLI, ACCOUNTS_RESERVE_AT_START = 50, ACCOUNTS_RUNS_AT_START = 1 };

enum { ACCOUNTS_QUIET_DAYS = 35, ACCOUNTS_ENDS_MOST = 64, ACCOUNTS_BOOK_BYTES = 31696 };

typedef struct accounts_row {
    uint64_t number;
    uint64_t person;
    uint64_t login;
    int64_t word_until_us;
    uint32_t login_version;
    uint16_t goal_milli;
    uint16_t reserve_milli;
    uint16_t runs_at_once;
    uint16_t name_bytes;
    uint8_t vendor;
    uint8_t basis;
    uint8_t own_work;
    uint8_t name_seal;
    uint8_t word;
    uint8_t is_closed;
    uint8_t reserved[6];
    char name[CREW_NAME_HELD_MOST];
} accounts_row;

typedef struct accounts_loan {
    uint64_t account;
    uint64_t person;
    uint64_t goal;
    int64_t until_us;
} accounts_loan;

typedef struct accounts_binding {
    uint64_t account;
    uint64_t goal;
    uint64_t person;
    int64_t used_us;
    uint8_t vendor;
    uint8_t reserved[7];
} accounts_binding;

typedef struct accounts_book {
    accounts_row rows[ACCOUNTS_MOST];
    accounts_loan loans[ACCOUNTS_LOANS];
    accounts_binding bindings[ACCOUNTS_BINDINGS];
    crew_vendor_rule rules[ACCOUNTS_VENDORS];
    uint64_t goals[ACCOUNTS_GOALS];
    uint64_t goals_known_up_to;
    uint64_t factory_owners[ACCOUNTS_FACTORY_OWNERS];
    uint32_t wake_s;
    uint32_t reserved;
} accounts_book;

typedef struct accounts_state {
    accounts_book book;
} accounts_state;

typedef struct accounts_use {
    uint64_t account;
    uint64_t person;
    uint64_t goal;
    int64_t now_us;
} accounts_use;

typedef struct accounts_wish {
    uint64_t goal;
    uint64_t person;
    uint8_t vendor;
    uint8_t reserved[7];
} accounts_wish;

_Static_assert(sizeof(accounts_row) == 160, "an account is 160 bytes");
_Static_assert(sizeof(accounts_loan) == 32, "a loan is 32 bytes");
_Static_assert(sizeof(accounts_binding) == 40, "a binding is 40 bytes");
_Static_assert(sizeof(accounts_book) == ACCOUNTS_BOOK_BYTES, "the book is 31,696 bytes");

extern const ev_module accounts_module;
extern const clockwake_probe accounts_clock_probe;

__attribute__((warn_unused_result)) const accounts_row *accounts_find(const accounts_book *book, uint64_t number);
__attribute__((warn_unused_result)) const accounts_binding *accounts_bound(const accounts_book *book, const accounts_wish *wish);
__attribute__((warn_unused_result)) const crew_vendor_rule *accounts_rule(const accounts_book *book, uint8_t vendor);
__attribute__((warn_unused_result)) bool accounts_owns_factory(const accounts_book *book, uint64_t person);
__attribute__((warn_unused_result)) bool accounts_loan_holds(const accounts_loan *loan, int64_t now_us);
__attribute__((warn_unused_result)) bool accounts_may_use(const accounts_book *book, const accounts_use *use);
__attribute__((warn_unused_result)) uint8_t accounts_word(const accounts_row *row, int64_t now_us);
__attribute__((warn_unused_result)) clockwake_need accounts_need(const accounts_book *book, int64_t now_us);

#endif
