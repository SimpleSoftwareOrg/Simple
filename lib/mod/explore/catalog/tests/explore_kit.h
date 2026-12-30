#ifndef LIB_MOD_EXPLORE_CATALOG_TESTS_EXPLORE_KIT_H
#define LIB_MOD_EXPLORE_CATALOG_TESTS_EXPLORE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/explore/catalog/explore_catalog.h"

enum { EXPLORE_KIT_ENTRIES = 18, EXPLORE_KIT_GOOD = 22, EXPLORE_KIT_LINE = 512 };

enum { EXPLORE_KIT_BYTES = EXPLORE_JUDGED_BYTES + (EXPLORE_JUDGED_MOST + 1) * EXPLORE_JUDGED_ROW_BYTES };

enum {
    EXPLORE_KIT_TARGET = 0,
    EXPLORE_KIT_JUDGED = 2,
    EXPLORE_KIT_FOUND = 3,
    EXPLORE_KIT_CASE_OPENED = 5,
    EXPLORE_KIT_CASE_CLOSED = 7,
    EXPLORE_KIT_VERSION_TOLD = 11,
    EXPLORE_KIT_RULE_NAMED = 13
};

typedef struct explore_kit_field {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} explore_kit_field;

typedef struct explore_kit_layout {
    const char *name;
    const explore_kit_field *fields;
    size_t field_count;
    const explore_kit_field *row;
    size_t row_count;
    ev_tail_form tail;
    uint32_t fixed_bytes;
    uint32_t tail_max_bytes;
    uint32_t row_bytes;
} explore_kit_layout;

typedef struct explore_kit_record {
    uint64_t number;
    uint32_t entry;
    uint32_t length;
    unsigned char bytes[EXPLORE_KIT_BYTES];
} explore_kit_record;

extern const char *const explore_kit_good[EXPLORE_KIT_GOOD];
extern const explore_kit_layout explore_kit_layouts[EXPLORE_KIT_ENTRIES];

__attribute__((warn_unused_result)) uint32_t explore_kit_width(ev_scalar scalar);
__attribute__((warn_unused_result)) uint64_t explore_kit_number(const unsigned char *place, uint32_t width);
void explore_kit_put(unsigned char *place, uint32_t width, uint64_t value);
__attribute__((warn_unused_result)) uint32_t explore_kit_length(uint32_t entry, const unsigned char *bytes);
__attribute__((warn_unused_result)) const explore_kit_field *explore_kit_find(uint32_t entry, core_str_t name);

__attribute__((warn_unused_result)) size_t explore_kit_repeats(core_str_t line, core_str_t *block);
__attribute__((warn_unused_result)) bool explore_kit_expand(core_str_t block, size_t place, char room[EXPLORE_KIT_LINE], core_str_t *line);
__attribute__((warn_unused_result)) bool explore_kit_read(core_str_t line, explore_kit_record *record);
__attribute__((warn_unused_result)) bool explore_kit_is_valid(const explore_kit_record *record);
__attribute__((warn_unused_result)) bool explore_kit_is_sound(const explore_kit_record *record);
__attribute__((warn_unused_result)) bool explore_kit_is_sound_with(const char *line, const char *changes);

#endif
