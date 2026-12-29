#ifndef LIB_IO_ES256_SRC_ES256_HEAP_H
#define LIB_IO_ES256_SRC_ES256_HEAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { ES256_HEAP_ALIGN = 16 };

typedef struct es256_heap_t {
    uint8_t *base;
    size_t size;
    size_t skew;
    size_t reached;
    bool refused;
} es256_heap_t;

__attribute__((warn_unused_result)) bool es256_heap_enter(es256_heap_t *heap, void *work, size_t work_size);

void es256_heap_leave(void);

__attribute__((warn_unused_result)) size_t es256_heap_used(const es256_heap_t *heap);
#endif
