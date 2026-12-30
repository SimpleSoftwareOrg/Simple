#ifndef APPS_CLUB_SCREENS_CLUBD_SCREENS_H
#define APPS_CLUB_SCREENS_CLUBD_SCREENS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/screenfile/screenfile.h"
#include "lib/view/screenfile/shelf/screenshelf.h"

typedef struct clubd_screens_try {
    const screenbook_book *book;
    core_str_t today;
    core_str_t name;
    core_str_t text;
    uint32_t number;
    uint8_t kind;
    uint8_t reserved[3];
} clubd_screens_try;

typedef struct clubd_screens_change {
    const screenbook_book *book;
    core_str_t name;
    core_str_t text;
    uint8_t kind;
    bool back;
    uint8_t reserved[6];
} clubd_screens_change;

__attribute__((warn_unused_result)) bool clubd_screens_check(const clubd_screens_change *change, core_buf_t *why);
__attribute__((warn_unused_result)) bool clubd_screens_standard(uint8_t kind, core_str_t name, core_str_t *text);
__attribute__((warn_unused_result)) uint32_t clubd_screens_standard_number(uint8_t kind, core_str_t name);
__attribute__((warn_unused_result)) bool clubd_screens_standard_at(uint8_t kind, uint32_t index, core_str_t *name, core_str_t *text);
__attribute__((warn_unused_result)) bool clubd_screens_try_address(const clubd_screens_try *tried, core_buf_t *out);
__attribute__((warn_unused_result)) core_str_t clubd_screens_unfit(size_t room);
__attribute__((warn_unused_result)) core_str_t clubd_screens_stand(screenshelf *shelf);
void clubd_screens_desk(screenfile_desk *desk, core_arena_t *room, core_arena_t *scratch);

#endif
