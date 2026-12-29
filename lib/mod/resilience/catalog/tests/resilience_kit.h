#ifndef LIB_MOD_RESILIENCE_CATALOG_TESTS_RESILIENCE_KIT_H
#define LIB_MOD_RESILIENCE_CATALOG_TESTS_RESILIENCE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/resilience/catalog/resilience_catalog.h"

enum { RESILIENCE_KIT_ENTRIES = 19, RESILIENCE_KIT_FIELDS = 162, RESILIENCE_KIT_BYTES = 72 };

typedef struct resilience_kit_field {
    core_str_t name;
    core_str_t scalar;
    uint32_t entry;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    uint64_t low;
    uint64_t high;
} resilience_kit_field;

typedef struct resilience_kit_layout {
    uint32_t count;
    bool whole;
    core_str_t names[RESILIENCE_KIT_ENTRIES];
    uint32_t bytes[RESILIENCE_KIT_ENTRIES];
    resilience_kit_field fields[RESILIENCE_KIT_FIELDS];
} resilience_kit_layout;

typedef struct resilience_kit_record {
    uint32_t entry;
    unsigned char bytes[RESILIENCE_KIT_BYTES];
} resilience_kit_record;

__attribute__((warn_unused_result)) const resilience_kit_layout *resilience_kit_read_layout(void);
__attribute__((warn_unused_result)) core_str_t resilience_kit_next(core_str_t *rest, const char *mark);
__attribute__((warn_unused_result)) uint32_t resilience_kit_width(core_str_t scalar);
void resilience_kit_put(unsigned char *place, uint32_t width, uint64_t value);
__attribute__((warn_unused_result)) bool resilience_kit_entry(core_str_t name, uint32_t *entry);
__attribute__((warn_unused_result)) const resilience_kit_field *resilience_kit_find(uint32_t entry, core_str_t name);
__attribute__((warn_unused_result)) bool resilience_kit_read(core_str_t line, resilience_kit_record *record);
__attribute__((warn_unused_result)) bool resilience_kit_valid(const resilience_kit_record *record);
__attribute__((warn_unused_result)) bool resilience_kit_sound(const resilience_kit_record *record);

#endif
