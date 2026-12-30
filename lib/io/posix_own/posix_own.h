#ifndef LIB_IO_POSIX_OWN_POSIX_OWN_H
#define LIB_IO_POSIX_OWN_POSIX_OWN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum { POWN_NOTHING = 0, POWN_FOUND, POWN_FAILED } pown_result;

typedef struct pown_span {
    uintptr_t start;
    uintptr_t end;
} pown_span;

typedef struct pown_report {
    uintptr_t where;
    uint64_t words;
} pown_report;

__attribute__((warn_unused_result)) uintptr_t pown_address(const void *place);
__attribute__((warn_unused_result)) bool pown_holds(const void *start, size_t bytes, uintptr_t address);
__attribute__((warn_unused_result)) pown_result pown_search(pown_span wanted, pown_report *report);
__attribute__((warn_unused_result)) bool pown_give_back(void *pages, size_t size);

#endif
