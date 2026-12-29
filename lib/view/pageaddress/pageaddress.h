#ifndef LIB_VIEW_PAGEADDRESS_PAGEADDRESS_H
#define LIB_VIEW_PAGEADDRESS_PAGEADDRESS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    PAGEADDRESS_TEXT_BYTES = 128,
    PAGEADDRESS_ROWS_MAX = 128,
    PAGEADDRESS_VALUES_MAX = 2,
    PAGEADDRESS_NAMED_MAX = 2,
    PAGEADDRESS_ROW_ID_BYTES = 64
};

typedef enum pageaddress_name {
    PAGEADDRESS_AFTER = 1,
    PAGEADDRESS_FROM,
    PAGEADDRESS_PICK,
    PAGEADDRESS_TRY,
    PAGEADDRESS_PART,
    PAGEADDRESS_ON,
    PAGEADDRESS_NIGHT,
    PAGEADDRESS_MONTH,
    PAGEADDRESS_SPAN
} pageaddress_name;

typedef enum pageaddress_fault {
    PAGEADDRESS_SOUND = 0,
    PAGEADDRESS_BAD_ROW,
    PAGEADDRESS_BAD_PATTERN,
    PAGEADDRESS_RESERVED,
    PAGEADDRESS_AMBIGUOUS,
    PAGEADDRESS_NO_PARENT,
    PAGEADDRESS_TOO_LONG,
    PAGEADDRESS_CIRCLE
} pageaddress_fault;

typedef struct pageaddress_row {
    const char *name;
    const char *pattern;
    const char *parent;
    const char *title;
    const char *thing;
    uint16_t area;
    uint16_t takes;
    uint8_t reserved[4];
    const char *says;
} pageaddress_row;

typedef struct pageaddress_named {
    core_str_t value;
    uint8_t name;
    uint8_t reserved[7];
} pageaddress_named;

typedef struct pageaddress {
    const pageaddress_row *row;
    core_str_t path[PAGEADDRESS_VALUES_MAX];
    pageaddress_named named[PAGEADDRESS_NAMED_MAX];
    uint8_t path_count;
    uint8_t named_count;
    uint8_t reserved[6];
} pageaddress;

__attribute__((warn_unused_result)) bool pageaddress_read(const pageaddress_row *rows, uint16_t count, core_str_t text, pageaddress *address);
__attribute__((warn_unused_result)) bool pageaddress_row_id_fits(core_str_t text);
__attribute__((warn_unused_result)) bool pageaddress_write(const pageaddress_row *rows, uint16_t count, const pageaddress *address, core_buf_t *text);
__attribute__((warn_unused_result)) pageaddress_fault pageaddress_sound(const pageaddress_row *rows, uint16_t count, uint16_t *bad_row);

#endif
