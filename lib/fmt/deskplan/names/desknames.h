#ifndef LIB_FMT_DESKPLAN_NAMES_DESKNAMES_H
#define LIB_FMT_DESKPLAN_NAMES_DESKNAMES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    DESKNAMES_END = 0x300000
};

typedef struct desknames_reader_t {
    core_str_t text;
    size_t pos;
    bool started;
} desknames_reader_t;

__attribute__((warn_unused_result)) bool desknames_valid(core_str_t name, size_t *bad_at);
__attribute__((warn_unused_result)) bool desknames_same(core_str_t left, core_str_t right);
__attribute__((warn_unused_result)) bool desknames_hides(core_str_t name);
__attribute__((warn_unused_result)) bool desknames_mixes(core_str_t name);
__attribute__((warn_unused_result)) uint32_t desknames_next(desknames_reader_t *reader);

#endif
