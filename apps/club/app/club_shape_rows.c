#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/club_shape.h"
#include "lib/mod/declare/declare.h"

static const char *const g_row_kinds[] = {
    [DECLARE_TOOL] = "tool",     [DECLARE_FAMILY] = "family",     [DECLARE_ACTION] = "action",
    [DECLARE_SERVER] = "server", [DECLARE_ENDPOINT] = "endpoint",
};

static uint16_t rows_of(const declare_table *table, uint8_t row_kind) {
    if (row_kind == DECLARE_TOOL) return table->tool_count;
    if (row_kind == DECLARE_FAMILY) return table->family_count;
    if (row_kind == DECLARE_ACTION) return table->action_count;
    if (row_kind == DECLARE_SERVER) return table->server == NULL ? 0 : 1;
    return table->endpoint_count;
}

static void put_name(core_buf_t *out, const char *name) {
    bool retired = name == NULL || name[0] == '\0';
    club_shape_put_word(out, retired ? "retired" : name);
}

static void put_action(core_buf_t *out, const declare_action *action) {
    if (action->name != NULL && action->name[0] != '\0') club_shape_put_word(out, action->family);
    put_name(out, action->name);
}

static void put_row_name(core_buf_t *out, const declare_table *table, uint8_t row_kind, uint16_t row) {
    if (row_kind == DECLARE_TOOL) {
        put_name(out, table->tools[row].name);
    } else if (row_kind == DECLARE_FAMILY) {
        put_name(out, table->families[row].name);
    } else if (row_kind == DECLARE_ACTION) {
        put_action(out, &table->actions[row]);
    } else if (row_kind == DECLARE_SERVER) {
        put_name(out, table->server->name);
    } else {
        put_name(out, table->endpoints[row].path);
    }
}

static void put_table(core_buf_t *out, const char *system, const declare_state *declared) {
    for (uint8_t row_kind = DECLARE_TOOL; row_kind <= DECLARE_ENDPOINT; row_kind++) {
        for (uint16_t row = 0; row < rows_of(&declared->table, row_kind); row++) {
            core_buf_put_str(out, core_str_from_cstr("declare"));
            club_shape_put_word(out, system);
            club_shape_put_number(out, declared->progress.own.system);
            club_shape_put_number(out, declared->progress.own.slot);
            club_shape_put_word(out, g_row_kinds[row_kind]);
            club_shape_put_number(out, row);
            put_row_name(out, &declared->table, row_kind, row);
            core_buf_put_char(out, '\n');
        }
    }
}

static void put_instances(core_buf_t *out, const char *system, const ev_instance *instances, uint16_t count) {
    for (uint16_t index = 0; instances != NULL && index < count; index++) {
        if (instances[index].module == &declare_module && instances[index].initial != NULL) {
            put_table(out, system, instances[index].initial);
        }
    }
}

void club_shape_put_rows(core_buf_t *out, const ev_application *application) {
    for (uint16_t index = 0; index < application->system_count; index++) {
        const ev_system *system = application->systems[index];
        for (uint16_t part = 0; system->subsystems != NULL && part < system->subsystem_count; part++) {
            put_instances(out, system->name, system->subsystems[part].instances, system->subsystems[part].instance_count);
        }
        put_instances(out, system->name, system->shared, system->shared_count);
    }
}
