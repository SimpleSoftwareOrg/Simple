#ifndef LIB_MOD_BUILDWORK_CATALOG_TESTS_BUILDWORK_KIT_H
#define LIB_MOD_BUILDWORK_CATALOG_TESTS_BUILDWORK_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/buildwork/catalog/buildwork_catalog.h"

enum { BUILDWORK_KIT_ENTRIES = 12, BUILDWORK_KIT_BYTES = BUILDWORK_ASKED_BYTES + BUILDWORK_QUESTION_MOST + 1 };

enum { BUILDWORK_KIT_ASKED = 0, BUILDWORK_KIT_ANSWERED = 3, BUILDWORK_KIT_WITHDRAWN = 6, BUILDWORK_KIT_PROOF_ASKED = 7 };

typedef enum buildwork_kit_line {
    BUILDWORK_KIT_ASK_EDIT,
    BUILDWORK_KIT_ASK_PARENTS,
    BUILDWORK_KIT_ASK_LATEST,
    BUILDWORK_KIT_ASK_DONE,
    BUILDWORK_KIT_ASK_BEFORE,
    BUILDWORK_KIT_ASK_PROOF,
    BUILDWORK_KIT_ASK_LANDING,
    BUILDWORK_KIT_ASK_SINGLE,
    BUILDWORK_KIT_ASK_NIGHT,
    BUILDWORK_KIT_ASK_DIFFERS,
    BUILDWORK_KIT_ASK_PERSON,
    BUILDWORK_KIT_ASK_LIST,
    BUILDWORK_KIT_ASK_PART,
    BUILDWORK_KIT_GREEN,
    BUILDWORK_KIT_RED,
    BUILDWORK_KIT_NOT_PROVEN,
    BUILDWORK_KIT_FAULT,
    BUILDWORK_KIT_REPEAT,
    BUILDWORK_KIT_JOINED,
    BUILDWORK_KIT_NOBODY,
    BUILDWORK_KIT_JOIN,
    BUILDWORK_KIT_CANCEL,
    BUILDWORK_KIT_TOLD,
    BUILDWORK_KIT_DOUBT,
    BUILDWORK_KIT_PROOFS,
    BUILDWORK_KIT_PROVEN,
    BUILDWORK_KIT_SAME,
    BUILDWORK_KIT_DIFFERS,
    BUILDWORK_KIT_NOT_DONE,
    BUILDWORK_KIT_NOTHING,
    BUILDWORK_KIT_RETURNED,
    BUILDWORK_KIT_TAKEN
} buildwork_kit_line;

typedef struct buildwork_kit_field {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} buildwork_kit_field;

typedef struct buildwork_kit_layout {
    const char *name;
    const buildwork_kit_field *fields;
    size_t field_count;
    const buildwork_kit_field *row;
    size_t row_count;
    ev_tail_form tail;
    uint32_t fixed_bytes;
    uint32_t tail_max_bytes;
    uint32_t row_bytes;
} buildwork_kit_layout;

typedef struct buildwork_kit_record {
    uint64_t number;
    uint32_t entry;
    uint32_t length;
    unsigned char bytes[BUILDWORK_KIT_BYTES];
} buildwork_kit_record;

enum { BUILDWORK_KIT_GOOD = 32 };

extern const char *const buildwork_kit_good[BUILDWORK_KIT_GOOD];
extern const buildwork_kit_layout buildwork_kit_layouts[BUILDWORK_KIT_ENTRIES];

__attribute__((warn_unused_result)) uint32_t buildwork_kit_width(ev_scalar scalar);
void buildwork_kit_set(unsigned char *place, uint32_t width, uint64_t value);
__attribute__((warn_unused_result)) bool buildwork_kit_change(buildwork_kit_record *record, const char *changes);
__attribute__((warn_unused_result)) bool buildwork_kit_read(core_str_t line, buildwork_kit_record *record);
__attribute__((warn_unused_result)) bool buildwork_kit_is_sound_with(const char *line, const char *changes);
__attribute__((warn_unused_result)) bool buildwork_kit_is_valid(const buildwork_kit_record *record);
__attribute__((warn_unused_result)) bool buildwork_kit_is_sound(const buildwork_kit_record *record);

#endif
