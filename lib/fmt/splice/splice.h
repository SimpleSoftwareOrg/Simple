#ifndef LIB_FMT_SPLICE_SPLICE_H
#define LIB_FMT_SPLICE_SPLICE_H

#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

typedef enum splice_kind { SPLICE_SAME = 0, SPLICE_CHANGED, SPLICE_FILLED, SPLICE_EMPTIED } splice_kind;

typedef enum splice_answer { SPLICE_APPLIED = 0, SPLICE_NO_FIT, SPLICE_NO_ROOM } splice_answer;

typedef struct splice_change {
    size_t place;
    size_t removed;
    core_str_t bytes;
} splice_change;

__attribute__((warn_unused_result)) splice_kind splice_of(core_str_t before, core_str_t after, splice_change *change);
__attribute__((warn_unused_result)) splice_answer splice_apply(core_str_t before, const splice_change *change, core_buf_t *into);

#endif
