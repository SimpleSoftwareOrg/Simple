#ifndef LIB_IO_POSIX_DL_SRC_RANGE_H
#define LIB_IO_POSIX_DL_SRC_RANGE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/io/posix_dl/posix_dl.h"

enum { PDL_PAGE = 4096 };

__attribute__((warn_unused_result)) bool pdl_copy_load_span(int32_t copy, bool round_pages, pdl_span *span);
__attribute__((warn_unused_result)) bool pdl_handle_range(void *handle, int32_t copy, bool round_pages, pdl_span *span);

#endif
