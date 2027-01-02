#ifndef LIB_VIEW_PAGEBLOCKS_BOUND_PAGEBLOCKS_BOUND_H
#define LIB_VIEW_PAGEBLOCKS_BOUND_PAGEBLOCKS_BOUND_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"
#include "lib/view/face/face.h"
#include "lib/view/rows/rows.h"
#include "lib/view/screenblock/screenblock_drawn.h"
#include "lib/view/screendoc/screendoc.h"

enum {
    PAGEBLOCKS_DOCUMENT_BYTES = SCREENDOC_BYTES_MAX,
    PAGEBLOCKS_DOCUMENT_PARTS = SCREENDOC_PARTS_MAX,
    PAGEBLOCKS_GIVEN = 8,
    PAGEBLOCKS_SETTINGS = 8,
    PAGEBLOCKS_GIVEN_BYTES = 512,
    PAGEBLOCKS_HANDED = 2,
    PAGEBLOCKS_PLACE_NIGHT = 1,
    PAGEBLOCKS_PLACE_MONTH = 2,
    PAGEBLOCKS_PLACE_THING = 4
};

typedef struct pageblocks_value {
    core_str_t name;
    core_str_t value;
} pageblocks_value;

typedef struct pageblocks_words {
    const char *name;
    const char *area;
    const char *calm;
    const char *one;
    const char *many;
    const char *more;
} pageblocks_words;

typedef struct pageblocks_part {
    const screenblock_drawn *drawn;
    const pageblocks_words *words;
    const screenblock_setting *settings;
    uint8_t setting_count;
    uint8_t reserved[7];
} pageblocks_part;

typedef struct pageblocks_given {
    const char *name;
    const char *parameter;
    uint16_t from;
    uint16_t bytes;
    uint8_t kind;
    uint8_t reserved[3];
} pageblocks_given;

typedef struct pageblocks_bound_source {
    uint64_t columns[ROWS_BOUND_WORDS];
    pageblocks_given given[PAGEBLOCKS_GIVEN];
    uint32_t classes;
    uint8_t given_count;
    bool pressed;
    uint8_t form_places;
    uint8_t reserved;
    char text[PAGEBLOCKS_GIVEN_BYTES];
} pageblocks_bound_source;

typedef struct pageblocks_bound {
    const pageblocks_part *part;
    const screendoc *doc;
    pageblocks_bound_source sources[SCREENBLOCK_SOURCES];
} pageblocks_bound;

typedef struct pageblocks_binding {
    const screendoc_rules *documents;
    const screenblock_rights *rights;
    core_arena_t *arena;
    core_arena_t *kept;
    core_buf_t *why;
} pageblocks_binding;

extern const char pageblocks_form_place_why[];

__attribute__((warn_unused_result)) bool pageblocks_bind_why(pageblocks_bound *bound, const pageblocks_part *part, const screenblock_need *need,
                                                             const pageblocks_binding *binding);
__attribute__((warn_unused_result)) bool pageblocks_bind(pageblocks_bound *bound, const pageblocks_part *part, const screendoc_rules *documents,
                                                         core_arena_t *arena);
__attribute__((warn_unused_result)) bool pageblocks_bound_fits_place(const pageblocks_bound *bound, uint8_t places);
__attribute__((warn_unused_result)) bool pageblocks_joined(const pageblocks_bound *bound);
__attribute__((warn_unused_result)) uint32_t pageblocks_shown(const pageblocks_part *part);
__attribute__((warn_unused_result)) const rows_table *pageblocks_table(const pageblocks_bound *bound, uint32_t place);
__attribute__((warn_unused_result)) bool pageblocks_documents(screendoc_rules *all, const pageblocks_part *part, const screendoc_rules *page,
                                                              core_arena_t *arena);
__attribute__((warn_unused_result)) const screenblock_setting *pageblocks_setting_named(const pageblocks_part *part, core_str_t name);
__attribute__((warn_unused_result)) bool pageblocks_setting_takes(const screenblock_setting *setting, core_str_t value);

#endif
