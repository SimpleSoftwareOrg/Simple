#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/buslink/catalog/buslink_ways.h"

typedef struct table_place {
    const ev_system *system;
    const ev_instance *instance;
    const buslink_ways *table;
} table_place;

static const ev_catalog *catalog_of(const ev_system *system, uint16_t scope) {
    if (scope == EV_SCOPE_FOREIGN) return system->foreign;
    for (uint32_t index = 0; index < system->subsystem_count; index++) {
        const ev_catalog *catalog = system->subsystems[index].catalog;
        if (catalog != NULL && catalog->scope == scope) return catalog;
    }
    return NULL;
}

static const ev_entry *entry_of(const ev_system *system, uint16_t kind) {
    const ev_catalog *catalog = catalog_of(system, kind / EV_SCOPE_KINDS);
    uint16_t position = kind % EV_SCOPE_KINDS;
    return catalog != NULL && position < catalog->entry_count ? catalog->entries[position] : NULL;
}

static bool is_first_of_its_slot(const ev_instance *instance, uint32_t bind) {
    for (uint32_t index = 0; index < bind; index++) {
        if (instance->binds[index].slot == instance->binds[bind].slot) return false;
    }
    return true;
}

static bool is_open(const ev_bind *bind) {
    return bind->slot >= BUSLINK_FIRST_SLOT && bind->slot < BUSLINK_FIRST_SLOT + BUSLINK_SLOTS;
}

static bool is_bound(const ev_instance *instance, uint16_t kind) {
    for (uint32_t index = 0; index < instance->bind_count; index++) {
        const ev_bind *bind = &instance->binds[index];
        if (bind->kind == kind && is_open(bind) && is_first_of_its_slot(instance, index)) return true;
    }
    return false;
}

static bool is_empty(const buslink_row *row) {
    static const buslink_row nothing;
    return memcmp(row, &nothing, sizeof nothing) == 0;
}

static bool same_way(const buslink_row *one, const buslink_row *other) {
    return one->into != 0 && one->list == other->list && one->system == other->system;
}

static bool named_before(const buslink_ways *table, uint32_t row) {
    for (uint32_t index = 0; index < row; index++) {
        if (same_way(&table->rows[index], &table->rows[row]) && table->rows[index].kind == table->rows[row].kind) return true;
    }
    return false;
}

static bool is_a_new_way(const buslink_ways *table, uint32_t row) {
    for (uint32_t index = 0; index < row; index++) {
        if (same_way(&table->rows[index], &table->rows[row])) return false;
    }
    return table->rows[row].into != 0;
}

static bool same_size(const buslink_row *row, const ev_entry *entry) {
    return row->fixed_bytes == entry->fixed_bytes && row->tail_bytes == entry->tail_max_bytes &&
           row->record_bytes == entry->tail_record_bytes;
}

static bool fits(const ev_entry *entry) {
    return entry->fixed_bytes <= BUSLINK_EVENT_MOST && entry->tail_max_bytes <= BUSLINK_EVENT_MOST - entry->fixed_bytes;
}

static buslink_fault row_fault(const table_place *place, uint32_t row) {
    const buslink_row *held = &place->table->rows[row];
    const ev_entry *entry = entry_of(place->system, held->into);
    if (is_empty(held)) return BUSLINK_TABLE_GOOD;
    if (held->into == 0) return BUSLINK_ROW_HALF_EMPTY;
    if (named_before(place->table, row)) return BUSLINK_ROW_TWICE;
    if (entry == NULL || !is_bound(place->instance, held->into)) return BUSLINK_ROW_NOT_BOUND;
    if (!same_size(held, entry)) return BUSLINK_ROW_OTHER_SIZE;
    return fits(entry) ? BUSLINK_TABLE_GOOD : BUSLINK_ROW_TOO_LARGE;
}

static bool ways_are_empty(const buslink_ways *table) {
    static const buslink_way nothing;
    for (uint32_t index = 0; index < BUSLINK_WAYS; index++) {
        if (memcmp(&table->ways[index], &nothing, sizeof nothing) != 0) return false;
    }
    return true;
}

static buslink_report rows_check(const table_place *place) {
    uint32_t ways = 0;
    for (uint16_t row = 0; row < BUSLINK_ROWS; row++) {
        buslink_fault fault = row_fault(place, row);
        if (is_a_new_way(place->table, row)) ways++;
        if (fault == BUSLINK_TABLE_GOOD && ways > BUSLINK_WAYS) fault = BUSLINK_TABLE_TOO_MANY_WAYS;
        if (fault != BUSLINK_TABLE_GOOD) return (buslink_report){.fault = fault, .row = row};
    }
    return (buslink_report){.fault = BUSLINK_TABLE_GOOD};
}

static buslink_report instance_check(const ev_system *system, const ev_instance *instance) {
    const table_place place = {.system = system, .instance = instance, .table = instance->initial};
    if (strcmp(instance->module->name, "buslink.take") != 0) return (buslink_report){.fault = BUSLINK_TABLE_GOOD};
    if (place.table == NULL) return (buslink_report){.fault = BUSLINK_TABLE_MISSING};
    if (!ways_are_empty(place.table)) return (buslink_report){.fault = BUSLINK_TABLE_NOT_FRESH};
    return rows_check(&place);
}

static buslink_report subsystem_check(const ev_system *system, const ev_subsystem *subsystem) {
    for (uint32_t index = 0; index < subsystem->instance_count; index++) {
        buslink_report report = instance_check(system, &subsystem->instances[index]);
        if (report.fault != BUSLINK_TABLE_GOOD) return report;
    }
    return (buslink_report){.fault = BUSLINK_TABLE_GOOD};
}

static buslink_report system_check(const ev_system *system) {
    for (uint32_t index = 0; index < system->subsystem_count; index++) {
        buslink_report report = subsystem_check(system, &system->subsystems[index]);
        if (report.fault != BUSLINK_TABLE_GOOD) return report;
    }
    return (buslink_report){.fault = BUSLINK_TABLE_GOOD};
}

buslink_report buslink_table_check(const ev_application *application) {
    for (uint16_t index = 0; index < application->system_count; index++) {
        buslink_report report = system_check(application->systems[index]);
        report.system = index;
        if (report.fault != BUSLINK_TABLE_GOOD) return report;
    }
    return (buslink_report){.fault = BUSLINK_TABLE_GOOD};
}
