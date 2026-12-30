#ifndef LIB_MOD_ACTS_TESTS_ACTS_PEOPLE_H
#define LIB_MOD_ACTS_TESTS_ACTS_PEOPLE_H

#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct acts_people_state {
    people_members members;
    people_teams teams;
} acts_people_state;

extern const ev_module acts_people_module;

#endif
