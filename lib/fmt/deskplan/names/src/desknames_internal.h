#ifndef LIB_FMT_DESKPLAN_NAMES_SRC_DESKNAMES_INTERNAL_H
#define LIB_FMT_DESKPLAN_NAMES_SRC_DESKNAMES_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/deskplan/names/desknames.h"

enum {
    DESKNAMES_BROKEN = 0x200000
};

typedef struct desknames_letter_t {
    uint32_t code;
    size_t len;
} desknames_letter_t;

typedef struct desknames_range_t {
    uint32_t first;
    uint32_t last;
} desknames_range_t;

__attribute__((warn_unused_result)) desknames_letter_t desknames_letter(core_str_t text, size_t start);
__attribute__((warn_unused_result)) bool desknames_in_ranges(uint32_t code, const desknames_range_t *ranges, size_t count);
__attribute__((warn_unused_result)) bool desknames_is_hidden(core_str_t name, size_t pos, size_t len);

#endif
