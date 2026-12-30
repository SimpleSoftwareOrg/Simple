#ifndef SYSTEMS_FACTORY_WORK_RUN_PATCH_PAGE_PATCH_PAGE_H
#define SYSTEMS_FACTORY_WORK_RUN_PATCH_PAGE_PATCH_PAGE_H

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/factory_work/run/page_rows/page_rows.h"

enum { PATCH_PAGE_WIDTH_MIN = PAGE_ROWS_WIDTH_MIN, PATCH_PAGE_LINES_MAX = PAGE_ROWS_LINES_MAX };

typedef page_ask patch_page_ask;
typedef page_got patch_page;

__attribute__((warn_unused_result)) patch_page patch_page_write(core_buf_t *into, core_str_t patch, const patch_page_ask *ask);

#endif
