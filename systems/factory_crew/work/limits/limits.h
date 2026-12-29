#ifndef SYSTEMS_FACTORY_CREW_WORK_LIMITS_LIMITS_H
#define SYSTEMS_FACTORY_CREW_WORK_LIMITS_LIMITS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/paceline/paceline.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_crew/work/catalog/crew_work_catalog.h"

enum { LIMITS_ACCOUNTS = 64, LIMITS_ROWS = 4, LIMITS_SENT_MOST = 64, LIMITS_BOOK_BYTES = 31784 };

enum { LIMITS_ASK_S = 600, LIMITS_AGAIN_S = 2280, LIMITS_RESET_MOVED_S = 60, LIMITS_HELD_AHEAD_S = 172800 };

enum { LIMITS_POINT_PPM = 10000 };

typedef struct limits_row {
    crew_limit_seen seen;
    paceline_state line;
    int64_t refused_us;
    int64_t refused_until_us;
    int64_t since_us;
    uint8_t pace;
    uint8_t reserved[7];
} limits_row;

typedef struct limits_held {
    int64_t until_us;
    uint8_t count;
    uint8_t said_empty;
    uint8_t said_end;
    uint8_t reserved[5];
} limits_held;

typedef struct limits_account {
    uint64_t number;
    uint64_t owner;
    int64_t word_until_us;
    uint16_t goal_milli;
    uint8_t vendor;
    uint8_t word;
    uint8_t is_closed;
    uint8_t reserved[3];
    limits_held held;
    limits_row rows[LIMITS_ROWS];
} limits_account;

typedef struct limits_run {
    uint64_t number;
    int64_t asked_us;
    uint8_t has_table;
    uint8_t reserved[7];
} limits_run;

typedef struct limits_book {
    limits_account accounts[LIMITS_ACCOUNTS];
    limits_run run;
    uint64_t starts;
    uint32_t lost_tables;
    uint32_t wake_s;
} limits_book;

typedef struct limits_state {
    limits_book book;
} limits_state;

_Static_assert(sizeof(limits_row) == 112, "a limit is 112 bytes");
_Static_assert(sizeof(limits_account) == 496, "an account is 496 bytes");
_Static_assert(sizeof(limits_book) == LIMITS_BOOK_BYTES, "the book is 31,784 bytes");

extern const ev_module limits_module;
extern const clockwake_probe limits_clock_probe;

__attribute__((warn_unused_result)) const limits_account *limits_find(const limits_book *book, uint64_t number);
__attribute__((warn_unused_result)) const limits_row *limits_row_of(const limits_account *account, uint8_t window, uint8_t group);
__attribute__((warn_unused_result)) uint8_t limits_pace(const limits_account *account, const limits_row *row, int64_t now_us);
__attribute__((warn_unused_result)) paceline_rule limits_rule(const limits_account *account);
__attribute__((warn_unused_result)) paceline_reading limits_reading(const limits_row *row);
__attribute__((warn_unused_result)) paceline_limit limits_refusal(const limits_row *row);
__attribute__((warn_unused_result)) bool limits_is_empty(const limits_account *account, int64_t now_us);
__attribute__((warn_unused_result)) clockwake_need limits_need(const limits_book *book, int64_t now_us);

#endif
