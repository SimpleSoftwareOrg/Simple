#ifndef APPS_CLUB_SCREENS_CLUBD_PAGES_H
#define APPS_CLUB_SCREENS_CLUBD_PAGES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/pageaddress/pageaddress.h"
#include "lib/view/screenblock/screenblock.h"
#include "lib/view/screenfile/screenfile.h"

enum { CLUBD_PAGES_ALIGN = 16, CLUBD_PAGES_TEXT_BYTES = 49152, CLUBD_PAGES_READ_BYTES = sizeof(screenfile_page) + SCREENFILE_TEXT_BYTES };

typedef struct clubd_page_about {
    const char *icon;
    const char *menu_with;
    screenblock_need need;
    uint16_t menu_place;
    uint16_t menu_with_place;
    bool closed;
    bool built_in;
    bool kept;
    uint8_t reserved[1];
} clubd_page_about;

typedef struct clubd_pages_tried {
    core_str_t name;
    core_str_t text;
    uint32_t number;
    uint32_t reserved;
} clubd_pages_tried;

typedef struct clubd_pages {
    pageaddress_row rows[PAGEADDRESS_ROWS_MAX];
    clubd_page_about about[PAGEADDRESS_ROWS_MAX];
    core_arena_t texts;
    uint64_t changes;
    const char *const *closed;
    const struct clubd_pages *stands;
    uint32_t closed_count;
    uint32_t left_out;
    uint32_t tried;
    uint16_t count;
    bool made;
    bool laying;
    bool tried_laid;
    uint8_t reserved[7];
    _Alignas(CLUBD_PAGES_ALIGN) unsigned char text[CLUBD_PAGES_TEXT_BYTES];
} clubd_pages;

_Static_assert(sizeof(clubd_pages) == 61520, "a table of the pages is 61,520 bytes");

typedef struct clubd_pages_room {
    core_str_t names[SCREENBOOK_DOCUMENTS];
    _Alignas(CLUBD_PAGES_ALIGN) unsigned char read[CLUBD_PAGES_READ_BYTES];
} clubd_pages_room;

typedef struct clubd_pages_work {
    const screenfile_program *program;
    core_arena_t *scratch;
    clubd_pages_room *room;
    clubd_pages_tried tried;
} clubd_pages_work;

void clubd_pages_close(clubd_pages *pages, const char *const *names, uint32_t count);
__attribute__((warn_unused_result)) bool clubd_pages_fresh(clubd_pages *pages, const screenbook_book *book, const clubd_pages_work *work);
__attribute__((warn_unused_result)) const pageaddress_row *clubd_pages_row(const clubd_pages *pages, const char *name);
__attribute__((warn_unused_result)) const clubd_page_about *clubd_pages_about(const clubd_pages *pages, const char *name);
__attribute__((warn_unused_result)) pageaddress_fault clubd_pages_fits(clubd_pages *pages, const screenfile_page *page);
__attribute__((warn_unused_result)) const clubd_pages *clubd_pages_live(const screenbook_book *book);
__attribute__((warn_unused_result)) const clubd_pages *clubd_pages_live_tried(const screenbook_book *book, const clubd_pages_tried *tried);
void clubd_pages_live_close(const char *const *names, uint32_t count);

#endif
