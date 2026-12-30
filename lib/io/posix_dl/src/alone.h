#ifndef LIB_IO_POSIX_DL_SRC_ALONE_H
#define LIB_IO_POSIX_DL_SRC_ALONE_H

#include <stdbool.h>
#include <stddef.h>

__attribute__((warn_unused_result)) bool pdl_alone(const unsigned char *bytes, size_t size);

#endif
