#include <stddef.h>
#include <string.h>

#include "lib/view/acttable/src/acttable_internal.h"

bool acttable_named(const char *name) {
    return name != NULL && name[0] != '\0';
}

const acttable_row *acttable_find(const acttable *table, const char *name) {
    if (table->rows == NULL || name == NULL) return NULL;
    for (uint32_t index = 0; index < table->count; index++) {
        const char *held = table->rows[index].name;
        if (acttable_named(held) && strcmp(held, name) == 0) return &table->rows[index];
    }
    return NULL;
}

static bool lacks(const acttable *table, const char *name) {
    return acttable_named(name) && acttable_find(table, name) == NULL;
}

const char *acttable_covers(const acttable *table, const declare_table *declared) {
    for (uint16_t index = 0; index < declared->tool_count; index++) {
        if (lacks(table, declared->tools[index].name)) return declared->tools[index].name;
    }
    for (uint16_t index = 0; index < declared->action_count; index++) {
        const declare_action *action = &declared->actions[index];
        const char *name = acttable_named(action->tool) ? action->tool : action->name;
        if (acttable_named(action->name) && lacks(table, name)) return name;
    }
    return NULL;
}
