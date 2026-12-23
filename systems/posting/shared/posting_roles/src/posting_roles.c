#include <stddef.h>

#include "systems/posting/shared/posting_roles/posting_roles.h"

static uint32_t role_row_of(const posting_roles_row *rows, uint32_t person) {
    uint32_t index = 0;
    while (index < POSTING_ROLES_CAP && (rows[index].used == 0u || rows[index].person != person)) index++;
    return index;
}

static uint32_t role_row_free(const posting_roles_row *rows) {
    uint32_t index = 0;
    while (index < POSTING_ROLES_CAP && rows[index].used != 0u) index++;
    return index;
}

bool posting_roles_set(posting_roles_row rows[POSTING_ROLES_CAP], uint32_t person, uint8_t role) {
    uint32_t slot;
    if (rows == NULL || person == 0u || role > POSTING_ROLES_HIGHEST) return false;
    slot = role_row_of(rows, person);
    if (role == POSTING_ROLES_NONE) {
        if (slot < POSTING_ROLES_CAP) rows[slot] = (posting_roles_row){0};
        return true;
    }
    if (slot == POSTING_ROLES_CAP) slot = role_row_free(rows);
    if (slot == POSTING_ROLES_CAP) return false;
    rows[slot] = (posting_roles_row){.person = person, .role = role, .used = 1u};
    return true;
}

uint8_t posting_roles_of(const posting_roles_row rows[POSTING_ROLES_CAP], uint32_t person) {
    uint32_t slot;
    if (rows == NULL || person == 0u) return POSTING_ROLES_NONE;
    slot = role_row_of(rows, person);
    if (slot == POSTING_ROLES_CAP || rows[slot].role > POSTING_ROLES_HIGHEST) return POSTING_ROLES_NONE;
    return rows[slot].role;
}
