#ifndef LIB_IO_POSIX_OWN_SRC_OWN_INTERNAL_H
#define LIB_IO_POSIX_OWN_SRC_OWN_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_own/posix_own.h"

enum { POWN_PAGE = 4096, POWN_SEGMENTS = 8, POWN_HEADS = 32 };

typedef struct pown_reader {
    int32_t memory;
    int32_t marks;
} pown_reader;

typedef struct pown_segments {
    pown_span spans[POWN_SEGMENTS];
    uint32_t count;
} pown_segments;

__attribute__((warn_unused_result)) bool pown_sys_segments(const pown_reader *reader, pown_segments *segments);
__attribute__((warn_unused_result)) bool pown_sys_open(pown_reader *reader);
void pown_sys_close(const pown_reader *reader);
__attribute__((warn_unused_result)) bool pown_sys_read(int32_t file, uint64_t offset, void *into, size_t size);

#endif
