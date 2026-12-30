#ifndef LIB_MOD_MEMBERS_PEOPLE_BOOK_PEOPLE_BOOK_H
#define LIB_MOD_MEMBERS_PEOPLE_BOOK_PEOPLE_BOOK_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/members/catalog/members_rules.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct people_yes {
    acts_accepted accepted;
    uint64_t seq;
} people_yes;

typedef struct people_agreed {
    uint32_t count;
    uint32_t reserved;
    people_yes rows[ACTS_OPEN_MOST];
} people_agreed;

typedef struct people_run {
    uint64_t starts;
    uint32_t wake_s;
    uint32_t told;
    uint32_t heard;
    uint32_t reserved;
} people_run;

typedef struct people_book_state {
    people_members members;
    people_teams teams;
    people_invites invites;
    people_owners owners;
    people_agreed agreed;
    people_run run;
} people_book_state;

typedef struct people_book_scratch {
    people_invites invites;
    people_agreed agreed;
    people_person row;
} people_book_scratch;

typedef struct people_open {
    const people_members *members;
    const people_invites *invites;
    const people_agreed *agreed;
    const people_run *run;
} people_open;

_Static_assert(sizeof(people_yes) == 96, "a yes that waits is 96 bytes");
_Static_assert(sizeof(people_run) == 24, "the run is 24 bytes");
_Static_assert(sizeof(people_book_state) == sizeof(people_members) + sizeof(people_teams) + sizeof(people_invites) +
                                                sizeof(people_owners) + sizeof(people_agreed) + sizeof(people_run),
               "the state is its six parts");

extern const ev_module people_book_module;
extern const clockwake_probe people_book_clock_probe;

__attribute__((warn_unused_result)) clockwake_need people_book_need(const people_open *open, int64_t time_us);
__attribute__((warn_unused_result)) clockwake_need people_book_need_view(const ev_view *view, int64_t time_us);

#endif
