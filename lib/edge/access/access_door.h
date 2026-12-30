#ifndef LIB_EDGE_ACCESS_ACCESS_DOOR_H
#define LIB_EDGE_ACCESS_ACCESS_DOOR_H

#include <stddef.h>

#include "lib/edge/access/access.h"
#include "lib/edge/sessioncheck/sessioncheck.h"

typedef const passkeys_sessions *(*edge_sessions_fn)(void *context);
typedef const people_members *(*edge_members_fn)(void *context);
typedef size_t (*edge_address_fn)(void *context, const people_person *member, char address[EDGE_LOCAL_EMAIL_MAX]);

typedef struct edge_door {
    edge_sessions_fn sessions;
    edge_members_fn members;
    edge_address_fn address;
    sessioncheck_used_fn used;
    void *context;
    core_str_t origin;
} edge_door;

#endif
