#ifndef LIB_VIEW_LANDING_LANDING_PROJECTS_H
#define LIB_VIEW_LANDING_LANDING_PROJECTS_H

#include <stdint.h>

#include "lib/mod/landing/catalog/landing_catalog.h"

enum { HANDS_PROJECTS = 32, HANDS_REPOSITORY_BYTES = 256, HANDS_BUILD_NAME_BYTES = 64 };

enum { ORDER_PROJECTS = 32 };

typedef struct hands_project {
    uint32_t project;
    uint32_t reserved;
    uint64_t memory_limit_bytes;
    char repository[HANDS_REPOSITORY_BYTES];
    char build_name[HANDS_BUILD_NAME_BYTES];
} hands_project;

typedef struct hands_projects {
    hands_project rows[HANDS_PROJECTS];
} hands_projects;

typedef struct order_project {
    uint8_t image[LANDING_DIGEST_BYTES];
    uint8_t program[LANDING_DIGEST_BYTES];
    uint8_t look[LANDING_DIGEST_BYTES];
    uint8_t rules[LANDING_DIGEST_BYTES];
    uint8_t judge[LANDING_DIGEST_BYTES];
    uint32_t project;
    uint32_t checks;
    uint32_t limit_ms;
    uint32_t hosted_checks;
    uint32_t without_hosted;
    uint32_t reserved;
} order_project;

typedef struct order_projects {
    order_project rows[ORDER_PROJECTS];
} order_projects;

_Static_assert(sizeof(hands_project) == 336, "a project has no hidden bytes");
_Static_assert(sizeof(order_project) == 184, "a project has no hidden bytes");

#endif
