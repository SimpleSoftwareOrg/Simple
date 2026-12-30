#ifndef SYSTEMS_FACTORY_FAULTS_FAULT_CATALOG_TESTS_FAULT_KIT_H
#define SYSTEMS_FACTORY_FAULTS_FAULT_CATALOG_TESTS_FAULT_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/factory_faults/fault/catalog/fault_catalog.h"

enum { FAULT_KIT_ENTRIES = 16, FAULT_KIT_BYTES = 64 + 120 + 2088 + 1 };

typedef enum fault_kit_line {
    FAULT_KIT_OPENED,
    FAULT_KIT_REFUSED,
    FAULT_KIT_KINDED,
    FAULT_KIT_ANSWERED,
    FAULT_KIT_PROVEN,
    FAULT_KIT_EXCUSE_WANTED,
    FAULT_KIT_EXCUSED,
    FAULT_KIT_CONTROL_WANTED,
    FAULT_KIT_SWEEP_WANTED,
    FAULT_KIT_WORK_CLOSED,
    FAULT_KIT_WISH_LOST,
    FAULT_KIT_EXCUSE_LOST,
    FAULT_KIT_WORK_UNDONE,
    FAULT_KIT_CLOSED,
    FAULT_KIT_OPENED_AGAIN,
    FAULT_KIT_GUARD_FAILED
} fault_kit_line;

typedef struct fault_kit_field {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} fault_kit_field;

typedef struct fault_kit_layout {
    const char *name;
    const fault_kit_field *fields;
    size_t field_count;
    uint32_t fixed_bytes;
    uint32_t tail_max_bytes;
} fault_kit_layout;

typedef struct fault_kit_record {
    uint64_t number;
    uint32_t entry;
    uint32_t length;
    unsigned char bytes[FAULT_KIT_BYTES];
} fault_kit_record;

typedef struct fault_kit_change {
    fault_kit_line line;
    const char *changes;
} fault_kit_change;

extern const fault_kit_layout fault_kit_layouts[FAULT_KIT_ENTRIES];
extern const char *const fault_kit_good[FAULT_KIT_ENTRIES];

__attribute__((warn_unused_result)) uint32_t fault_kit_width(ev_scalar scalar);
__attribute__((warn_unused_result)) bool fault_kit_read(core_str_t line, fault_kit_record *record);
__attribute__((warn_unused_result)) bool fault_kit_change_to(fault_kit_record *record, const char *changes);
__attribute__((warn_unused_result)) bool fault_kit_is_valid(const fault_kit_record *record);
__attribute__((warn_unused_result)) bool fault_kit_is_sound(const fault_kit_record *record);
__attribute__((warn_unused_result)) bool fault_kit_line_is_sound(const char *line);
__attribute__((warn_unused_result)) const char *fault_kit_wrong(const fault_kit_change *change, bool want);

#endif
