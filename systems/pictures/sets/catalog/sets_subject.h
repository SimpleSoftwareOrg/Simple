#ifndef SYSTEMS_PICTURES_SETS_CATALOG_SETS_SUBJECT_H
#define SYSTEMS_PICTURES_SETS_CATALOG_SETS_SUBJECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/pictures/sets/catalog/sets_catalog.h"

enum { SETS_BRAND_FIRST = 1, SETS_BRAND_LAST = 8 };

typedef struct sets_span {
    uint32_t first_day;
    uint8_t brand;
} sets_span;

__attribute__((warn_unused_result)) bool sets_subject_build(uint8_t kind, const sets_span *span, uint8_t *subject);

__attribute__((warn_unused_result)) bool sets_subject_read(uint8_t kind, const uint8_t *subject, sets_span *span);

#endif
