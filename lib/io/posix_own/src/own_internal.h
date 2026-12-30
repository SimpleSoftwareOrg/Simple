#ifndef LIB_IO_POSIX_OWN_SRC_OWN_INTERNAL_H
#define LIB_IO_POSIX_OWN_SRC_OWN_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_own/posix_own.h"

enum { POWN_PAGE = 4096, POWN_MAPS = 2048, POWN_MAP_TEXT = 262144 };

typedef struct pown_reader {
    int32_t memory;
    int32_t marks;
} pown_reader;

typedef struct pown_maps {
    pown_span spans[POWN_MAPS];
    bool named[POWN_MAPS];
    uint32_t count;
    uint32_t stack;
    bool shadowed;
} pown_maps;

__attribute__((warn_unused_result)) bool pown_maps_read(pown_maps *maps, const char *text, size_t length);
__attribute__((warn_unused_result)) bool pown_sys_maps(char *text, size_t room, size_t *length);
__attribute__((warn_unused_result)) bool pown_sys_alone(void);
__attribute__((warn_unused_result)) bool pown_sys_registers(void);
__attribute__((warn_unused_result)) bool pown_sys_unmark(void);
__attribute__((warn_unused_result)) bool pown_sys_open(pown_reader *reader);
void pown_sys_close(const pown_reader *reader);
__attribute__((warn_unused_result)) bool pown_sys_read(int32_t file, uint64_t offset, void *into, size_t size);

#endif
