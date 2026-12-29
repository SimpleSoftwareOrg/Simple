#ifndef LIB_FMT_USELINE_SRC_USELINE_FORM_H
#define LIB_FMT_USELINE_SRC_USELINE_FORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/useline/useline.h"

enum { USELINE_SESSION_SIGNS = 16, USELINE_NUMBER_SIGNS = 8, USELINE_FIELDS_MOST = 8 };

typedef enum { USELINE_DECIMAL = 0, USELINE_HASH, USELINE_BROWSER, USELINE_PLATFORM, USELINE_BRAND } useline_look_of;

typedef struct useline_field {
    size_t offset;
    useline_look_of look;
    bool may_miss;
    int64_t low;
    int64_t high;
} useline_field;

typedef struct useline_shape {
    char letter;
    uint32_t count;
    const useline_field *fields;
} useline_shape;

__attribute__((warn_unused_result)) const useline_shape *useline_shape_of(useline_kind kind);
__attribute__((warn_unused_result)) const char *useline_word(useline_look_of look, int64_t place);
__attribute__((warn_unused_result)) bool useline_value_ok(const useline_field *field, int64_t value);
__attribute__((warn_unused_result)) bool useline_hex_read(core_str_t text, size_t signs, uint64_t *value);
void useline_hex_write(core_buf_t *into, size_t signs, uint64_t value);

#endif
