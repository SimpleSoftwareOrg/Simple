#ifndef LIB_IO_POSIX_DL_SRC_PLACE_H
#define LIB_IO_POSIX_DL_SRC_PLACE_H

#include <stdint.h>

__attribute__((warn_unused_result)) void *pdl_place_open(int32_t copy, const char *path);

#endif
