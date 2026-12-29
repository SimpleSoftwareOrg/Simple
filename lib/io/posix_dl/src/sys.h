#ifndef LIB_IO_POSIX_DL_SRC_SYS_H
#define LIB_IO_POSIX_DL_SRC_SYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

__attribute__((warn_unused_result)) bool pdl_sys_has_loader(void);
__attribute__((warn_unused_result)) int32_t pdl_sys_sealed_copy(int32_t source, size_t most, size_t *size);
__attribute__((warn_unused_result)) void *pdl_sys_map(int32_t copy, size_t size);
void pdl_sys_unmap(void *bytes, size_t size);
__attribute__((warn_unused_result)) void *pdl_sys_load(int32_t copy);
__attribute__((warn_unused_result)) const void *pdl_sys_symbol(void *handle, const char *name, size_t least);
__attribute__((warn_unused_result)) bool pdl_sys_unload(void *handle);
void pdl_sys_drop(int32_t copy);
__attribute__((warn_unused_result)) const char *pdl_sys_reason(void);

#endif
