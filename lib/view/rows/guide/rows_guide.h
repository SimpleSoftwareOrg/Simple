#ifndef LIB_VIEW_ROWS_GUIDE_ROWS_GUIDE_H
#define LIB_VIEW_ROWS_GUIDE_ROWS_GUIDE_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "lib/view/rows/rows.h"

__attribute__((warn_unused_result)) bool rows_guide(const rows_table *table, core_buf_t *out);

#endif
