#ifndef LIB_VIEW_PAGEADDRESS_SRC_PAGEADDRESS_INTERNAL_H
#define LIB_VIEW_PAGEADDRESS_SRC_PAGEADDRESS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/pageaddress/pageaddress.h"

typedef enum pageaddress_kind {
    PAGEADDRESS_KIND_NIGHT = 0,
    PAGEADDRESS_KIND_MONTH,
    PAGEADDRESS_KIND_NUMBER,
    PAGEADDRESS_KIND_ID,
    PAGEADDRESS_KIND_NAME,
    PAGEADDRESS_KIND_OWN,
    PAGEADDRESS_KIND_TILL,
    PAGEADDRESS_KIND_EIK,
    PAGEADDRESS_KIND_PLACE,
    PAGEADDRESS_KIND_FORM,
    PAGEADDRESS_KIND_FIELD,
    PAGEADDRESS_KIND_COUNT
} pageaddress_kind;

typedef struct pageaddress_step {
    core_str_t word;
    uint8_t kind;
    bool fixed;
    uint8_t reserved[6];
} pageaddress_step;

bool pageaddress_kind_accepts(pageaddress_kind kind, core_str_t text);
uint16_t pageaddress_kind_longest(pageaddress_kind kind);
bool pageaddress_kinds_overlap(pageaddress_kind first, pageaddress_kind second);
bool pageaddress_kind_find(core_str_t word, uint8_t *kind);
bool pageaddress_name_accepts(uint8_t name, core_str_t value);
bool pageaddress_name_find(core_str_t word, uint8_t *name);
core_str_t pageaddress_name_word(uint8_t name);

bool pageaddress_segment(core_str_t *rest, core_str_t *segment);
bool pageaddress_pattern_step(core_str_t *rest, pageaddress_step *step);
bool pageaddress_match_path(const pageaddress_row *rows, uint16_t count, core_str_t path, pageaddress *address);

#endif
