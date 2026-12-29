#ifndef LIB_VIEW_SCREENFRAME_TESTS_SCREENFRAME_PAGE_KIT_H
#define LIB_VIEW_SCREENFRAME_TESTS_SCREENFRAME_PAGE_KIT_H

#include "lib/view/screenframe/screenframe.h"

enum { PAGE_KIT_ALERTS = 0, PAGE_KIT_WAITING, PAGE_KIT_SHIFTS, PAGE_KIT_NIGHTS, PAGE_KIT_SOURCES };

typedef struct page_kit {
    screenframe_page page;
    screenframe_source sources[PAGE_KIT_SOURCES];
    const json_value_t *data;
    const json_value_t *parts;
    screenframe_room room;
} page_kit;

__attribute__((warn_unused_result)) page_kit *page_kit_begin(const char *document);
__attribute__((warn_unused_result)) const json_value_t *page_kit_rows(const char *unit, uint32_t first, uint32_t count);
__attribute__((warn_unused_result)) const char *page_kit_today(void);
__attribute__((warn_unused_result)) bool page_kit_read(page_kit *kit, core_str_t lines);
__attribute__((warn_unused_result)) bool page_kit_write(page_kit *kit);
__attribute__((warn_unused_result)) const char *page_kit_lines(void);
__attribute__((warn_unused_result)) const json_value_t *page_kit_field(const char *message, const char *field);
__attribute__((warn_unused_result)) const char *page_kit_word(const page_kit *kit, const char *name);
__attribute__((warn_unused_result)) const json_value_t *page_kit_part(const page_kit *kit, const char *name);
__attribute__((warn_unused_result)) size_t page_kit_shown(const page_kit *kit, const char *source);
__attribute__((warn_unused_result)) core_str_t page_kit_id(const page_kit *kit, const char *source, size_t row);

extern const screenframe_note page_kit_unseen;
extern const char page_kit_post[];
extern const char page_kit_long[];
extern const char page_kit_alert[];
extern const char page_kit_shift[];
extern const char page_kit_night[];

#endif
