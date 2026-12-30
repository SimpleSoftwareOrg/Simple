#ifndef LIB_VIEW_SCREENBLOCK_SCREENBLOCK_DRAWN_H
#define LIB_VIEW_SCREENBLOCK_SCREENBLOCK_DRAWN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/face/face.h"
#include "lib/view/rows/rows.h"
#include "lib/view/screenblock/screenblock.h"
#include "lib/view/screendoc/screendoc.h"

enum { SCREENBLOCK_SOURCES = 3, SCREENBLOCK_CLASSES = 9, SCREENBLOCK_TITLE_BYTES = 40 };

typedef struct screenblock_joining {
    rows_data sources[SCREENBLOCK_SOURCES];
    unsigned char *place;
    rows_start *start;
    int64_t now_utc;
    uint32_t capacity;
    bool read[SCREENBLOCK_SOURCES];
    bool cut[SCREENBLOCK_SOURCES];
    uint8_t reserved[6];
} screenblock_joining;

typedef struct screenblock_drawn {
    const char *name;
    const char *document;
    const char *narrow;
    const char *pressed;
    const face_source *sources;
    rows_fill_fn join;
    const rows_table *joined;
    uint16_t number;
    uint8_t source_count;
    uint8_t reserved[5];
} screenblock_drawn;

typedef struct screenblock_read_need {
    const char *read;
    screenblock_need need;
} screenblock_read_need;

typedef struct screenblock_rights {
    const screenblock_read_need *reads;
    const screenblock_need *classes;
    uint16_t read_count;
    uint16_t class_count;
    uint8_t reserved[4];
} screenblock_rights;

typedef enum {
    SCREENBLOCK_SOUND = 0,
    SCREENBLOCK_WORDS_BROKEN,
    SCREENBLOCK_SETTING_BROKEN,
    SCREENBLOCK_HALVES_DIFFER,
    SCREENBLOCK_DOCUMENT_MISSING,
    SCREENBLOCK_SOURCES_BROKEN,
    SCREENBLOCK_JOIN_BROKEN,
    SCREENBLOCK_DOCUMENT_DIFFERS,
    SCREENBLOCK_NEED_MISSING,
    SCREENBLOCK_NEED_UNSAYABLE,
    SCREENBLOCK_NEED_DIFFERS
} screenblock_fault;

__attribute__((warn_unused_result)) screenblock_fault screenblock_words_check(const screenblock_row *row);
__attribute__((warn_unused_result)) screenblock_fault screenblock_halves_check(const screenblock_row *row, const screenblock_drawn *drawn);
__attribute__((warn_unused_result)) screenblock_fault screenblock_need_derive(const screenblock_drawn *drawn, const screendoc *doc,
                                                                              const screenblock_rights *rights, screenblock_need *need);
__attribute__((warn_unused_result)) screenblock_fault screenblock_need_check(const screenblock_row *row, const screenblock_drawn *drawn, const screendoc *doc,
                                                                             const screenblock_rights *rights);
__attribute__((warn_unused_result)) bool screenblock_need_sound(const screenblock_need *need);
__attribute__((warn_unused_result)) bool screenblock_setting_sound(const screenblock_setting *setting);
__attribute__((warn_unused_result)) bool screenblock_need_covers(const screenblock_need *asked, const screenblock_need *least);
__attribute__((warn_unused_result)) bool screenblock_setting_takes(const screenblock_setting *setting, core_str_t value, core_buf_t *sentence);
__attribute__((warn_unused_result)) bool screenblock_join_run(const screenblock_drawn *drawn, const screenblock_joining *joining, rows_data *joined);

#endif
