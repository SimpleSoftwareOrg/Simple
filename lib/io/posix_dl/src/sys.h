#ifndef LIB_IO_POSIX_DL_SRC_SYS_H
#define LIB_IO_POSIX_DL_SRC_SYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_dl/posix_dl.h"

__attribute__((warn_unused_result)) bool pdl_sys_has_loader(void);
__attribute__((warn_unused_result)) int32_t pdl_sys_sealed_copy(int32_t source, const char *label, size_t most, size_t *size);
__attribute__((warn_unused_result)) bool pdl_sys_is_sealed(int32_t copy, size_t size);
__attribute__((warn_unused_result)) void *pdl_sys_map(int32_t copy, size_t size);
void pdl_sys_unmap(void *bytes, size_t size);
__attribute__((warn_unused_result)) bool pdl_sys_is_table(void *handle, const void *address, size_t least);
void pdl_sys_drop(int32_t copy);
void pdl_sys_never_again(pdl_span place);

#endif
