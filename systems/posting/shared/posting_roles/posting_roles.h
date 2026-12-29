#ifndef SYSTEMS_POSTING_SHARED_POSTING_ROLES_POSTING_ROLES_H
#define SYSTEMS_POSTING_SHARED_POSTING_ROLES_POSTING_ROLES_H

#include <stdbool.h>
#include <stdint.h>

enum { POSTING_ROLES_CAP = 128, POSTING_ROLES_NONE = 0, POSTING_ROLES_HIGHEST = 2 };

typedef struct posting_roles_row {
    uint32_t person;
    uint8_t role;
    uint8_t used;
    uint8_t reserved[2];
} posting_roles_row;

__attribute__((warn_unused_result)) bool posting_roles_set(posting_roles_row rows[POSTING_ROLES_CAP], uint32_t person, uint8_t role);
__attribute__((warn_unused_result)) uint8_t posting_roles_of(const posting_roles_row rows[POSTING_ROLES_CAP], uint32_t person);

#endif
