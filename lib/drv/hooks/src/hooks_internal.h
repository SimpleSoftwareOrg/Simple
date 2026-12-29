#ifndef LIB_DRV_HOOKS_SRC_HOOKS_INTERNAL_H
#define LIB_DRV_HOOKS_SRC_HOOKS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/hooks/hooks.h"

typedef enum hooks_field_index_t {
    HOOKS_FIELD_LENGTH = 0,
    HOOKS_FIELD_TRANSFER,
    HOOKS_FIELD_SIGNATURE,
    HOOKS_FIELD_COUNT
} hooks_field_index_t;

typedef struct hooks_field_t {
    hooks_bytes_t value;
    uint32_t count;
} hooks_field_t;

typedef struct hooks_fields_t {
    hooks_field_t field[HOOKS_FIELD_COUNT];
    hooks_bytes_t method;
    hooks_bytes_t target;
} hooks_fields_t;

__attribute__((warn_unused_result)) uint16_t hooks_scan_fields(const uint8_t *bytes, size_t end, hooks_fields_t *fields);
__attribute__((warn_unused_result)) bool hooks_bytes_valid(hooks_bytes_t value);
__attribute__((warn_unused_result)) hooks_product_t hooks_product_of(hooks_route_t route);
__attribute__((warn_unused_result)) bool hooks_route_is_delivery(hooks_route_t route);

#endif
