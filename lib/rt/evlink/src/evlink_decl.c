#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evlink/src/evlink_internal.h"

uint16_t evlink_system_total(const evlink *links) {
    uint16_t count = evplan_system_count(links->args.plan);
    return count > EV_MAX_SYSTEMS ? EV_MAX_SYSTEMS : count;
}

const ev_system *evlink_system_decl(const evlink *links, uint16_t system) {
    const ev_application *application = links->args.plan->application;
    if (system >= evlink_system_total(links) || application == NULL || application->systems == NULL) return NULL;
    return application->systems[system];
}

const ev_route *evlink_route_decl(const evlink *links, uint16_t route) {
    const ev_application *application = links->args.plan->application;
    if (!links->args.plan->built || application == NULL || application->routes == NULL) return NULL;
    if (route >= application->route_count || route >= EV_MAX_ROUTES) return NULL;
    return &application->routes[route];
}

const ev_catalog *evlink_catalog_of(const ev_system *system, uint16_t scope) {
    uint16_t index;
    if (scope == EV_SCOPE_RUNTIME) return &ev_rt_catalog;
    if (scope == EV_SCOPE_FOREIGN) return system->foreign;
    if (scope < EV_SCOPE_FIRST_SUBSYSTEM || scope > EV_SCOPE_LAST_SUBSYSTEM || system->subsystems == NULL) return NULL;
    for (index = 0; index < system->subsystem_count && index < EV_MAX_SUBSYSTEMS; index++) {
        const ev_catalog *catalog = system->subsystems[index].catalog;
        if (catalog != NULL && catalog->scope == scope) return catalog;
    }
    return NULL;
}

uint16_t evlink_catalog_count(const ev_system *system) {
    uint16_t count = 0;
    uint16_t scope;
    for (scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        if (evlink_catalog_of(system, scope) != NULL) count++;
    }
    return count;
}

uint16_t evlink_outlet_count(const ev_system *system) {
    if (system->outlets == NULL) return 0;
    return system->outlet_count > EV_MAX_OUTLETS ? EV_MAX_OUTLETS : system->outlet_count;
}

void evlink_name_field(const char *name, unsigned char *field) {
    size_t length = 0;
    memset(field, 0, EVLINK_NAME_BYTES);
    while (name != NULL && length < EVLINK_NAME_BYTES - 1 && name[length] != '\0') length++;
    if (length > 0) memcpy(field, name, length);
}

uint64_t evlink_floor(const evlink *links) {
    return links->import_end > EVLINK_FIRST_RECORD ? links->import_end : EVLINK_FIRST_RECORD;
}

bool evlink_kind_known(const evlink *links, uint16_t system, uint16_t kind) {
    const ev_system *decl = evlink_system_decl(links, system);
    uint16_t scope = kind / EV_SCOPE_KINDS;
    const ev_catalog *catalog = decl == NULL ? NULL : evlink_catalog_of(decl, scope);
    return catalog != NULL && (uint32_t)(kind % EV_SCOPE_KINDS) < catalog->entry_count;
}

static bool same_tuple(const ev_route *declared, const evlink_route *stored) {
    if (declared->from != stored->from || declared->from_kind != stored->from_kind) return false;
    return declared->into == stored->into && declared->into_kind == stored->into_kind;
}

bool evlink_retired(const evlink *links, const evlink_route *stored) {
    const ev_application *application = links->args.plan->application;
    uint16_t index;
    if (application == NULL || application->retired == NULL) return false;
    for (index = 0; index < application->retired_count && index < EV_MAX_ROUTES; index++) {
        if (same_tuple(&application->retired[index], stored)) return true;
    }
    return false;
}
