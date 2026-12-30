#ifndef LIB_IO_ES256_SRC_ES256_HEAP_H
#define LIB_IO_ES256_SRC_ES256_HEAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { ES256_HEAP_ALIGN = 16, ES256_KEY_WORK_BYTES = 384 };

__attribute__((warn_unused_result)) bool es256_heap_enter(void *work, size_t work_size);

__attribute__((warn_unused_result)) bool es256_heap_enter_key(void);

void es256_heap_leave(void);

__attribute__((warn_unused_result)) bool es256_heap_refused(void);

__attribute__((warn_unused_result)) size_t es256_heap_used(void);
#endif
