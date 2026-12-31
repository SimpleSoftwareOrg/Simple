#ifndef LIB_IO_POSIX_OWN_POSIX_OWN_H
#define LIB_IO_POSIX_OWN_POSIX_OWN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { POWN_PARTS = 8, POWN_TURN_PAGES = 1024, POWN_WIPED_BYTES = 262144, POWN_STACK_MOST = 196608, POWN_MAP_TEXT = 262144, POWN_MAP_MOST = 196608 };

typedef enum { POWN_NOTHING = 0, POWN_FOUND, POWN_FAILED, POWN_GOING } pown_result;

typedef struct pown_span {
    uintptr_t start;
    uintptr_t end;
} pown_span;

typedef struct pown_search {
    pown_span file;
    pown_span parts[POWN_PARTS];
    uint32_t part_count;
    bool marked;
    bool narrow;
    uintptr_t place;
    uintptr_t where;
    uintptr_t found;
    uint64_t words;
    uint64_t last_words;
    size_t maps_bytes;
    bool maps_full;
} pown_search;

__attribute__((warn_unused_result)) uintptr_t pown_address(const void *place);
__attribute__((warn_unused_result)) bool pown_holds(const void *start, size_t bytes, uintptr_t address);
__attribute__((warn_unused_result)) bool pown_open(void);
__attribute__((warn_unused_result)) bool pown_opened(void);
void pown_mark(void);
__attribute__((warn_unused_result)) size_t pown_wipe(void);
__attribute__((warn_unused_result)) pown_result pown_begin(pown_search *search);
__attribute__((warn_unused_result)) pown_result pown_turn(pown_search *search);
__attribute__((warn_unused_result)) bool pown_give_back(void *pages, size_t size);

#endif
