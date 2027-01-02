#ifndef LIB_VIEW_SCREENFILE_SHELF_SCREENSHELF_H
#define LIB_VIEW_SCREENFILE_SHELF_SCREENSHELF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"
#include "lib/view/screenfile/screenfile.h"

enum { SCREENSHELF_BYTES = 10485760, SCREENSHELF_SLOTS = 256 };

typedef struct screenshelf_slot {
    screenfile_ask ask;
    const screenfile_block *block;
    const screenfile_page *page;
    screenfile_glance glance;
} screenshelf_slot;

typedef struct screenshelf {
    core_arena_t arena;
    size_t standing_bytes;
    uint32_t standing;
    uint32_t count;
    bool full;
    uint8_t reserved[7];
    screenshelf_slot slots[SCREENSHELF_SLOTS];
    _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[SCREENSHELF_BYTES];
} screenshelf;

void screenshelf_clear(screenshelf *shelf);
void screenshelf_stand(screenshelf *shelf);
void screenshelf_make_room(screenshelf *shelf);
__attribute__((warn_unused_result)) const screenfile_block *screenshelf_block(screenshelf *shelf, const screenfile_desk *desk, const screenfile_ask *ask);
__attribute__((warn_unused_result)) const screenfile_page *screenshelf_page(screenshelf *shelf, const screenfile_desk *desk, const screenfile_ask *ask);
__attribute__((warn_unused_result)) bool screenshelf_glance(screenshelf *shelf, const screenfile_desk *desk, const screenfile_ask *ask,
                                                            screenfile_glance *glance);

#endif
