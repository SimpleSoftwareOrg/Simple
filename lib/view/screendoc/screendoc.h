#ifndef LIB_VIEW_SCREENDOC_SCREENDOC_H
#define LIB_VIEW_SCREENDOC_SCREENDOC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/rows/rows.h"

enum {
    SCREENDOC_BYTES_MAX = 32768,
    SCREENDOC_VALUES_MAX = 3000,
    SCREENDOC_ARENA_BYTES = 524288,
    SCREENDOC_REASONS_MAX = 8,
    SCREENDOC_REASONS_BYTES = 8192,
    SCREENDOC_PARTS_MAX = 160,
    SCREENDOC_SOURCES_MAX = 8,
    SCREENDOC_DEPTH_MAX = 16,
    SCREENDOC_LISTED_MAX = 24,
    SCREENDOC_ROWS_MAX = 40,
    SCREENDOC_TITLE_MAX = 40,
    SCREENDOC_WORDS_MAX = 4096,
    SCREENDOC_DRAWN_MAX = 380,
    SCREENDOC_STORED_MAX = 5600,
    SCREENDOC_KEPT_MAX = 16384,
    SCREENDOC_SENT_MAX = 57344,
    SCREENDOC_LINES_BEFORE_MAX = 24,
    SCREENDOC_COLUMNS_MAX = 256,
    SCREENDOC_LISTS_MAX = 64,
    SCREENDOC_MARK_BITS = 64,
    SCREENDOC_CHOICES_MAX = 16,
    SCREENDOC_ARGUMENT_BYTES = 64,
    SCREENDOC_PARAMETERS_MAX = 8,
    SCREENDOC_LINKS_MAX = 8, SCREENDOC_LINK_NAME_BYTES = 24
};

typedef enum {
    SCREENDOC_ARGUMENT_NUMBER = 0,
    SCREENDOC_ARGUMENT_NIGHT = 1,
    SCREENDOC_ARGUMENT_RANGE = 2,
    SCREENDOC_ARGUMENT_MONTH = 3,
    SCREENDOC_ARGUMENT_CHOICE = 4,
    SCREENDOC_ARGUMENT_PICK = 5,
    SCREENDOC_ARGUMENT_WORDS = 6,
    SCREENDOC_ARGUMENT_PLACE = 7
} screendoc_argument_kind;

typedef struct screendoc_argument {
    const char *name;
    const char *const *choices;
    int32_t least;
    int32_t most;
    uint16_t choice_count;
    uint8_t kind;
    uint8_t reserved[5];
} screendoc_argument;

typedef struct screendoc_parameter {
    const char *name;
    uint8_t kind;
    uint8_t reserved[7];
} screendoc_parameter;

typedef struct screendoc_read {
    const char *name;
    const rows_table *table;
    const char *says;
    const char *const *choose;
    const screendoc_argument *arguments;
    uint16_t choose_count;
    uint16_t argument_count;
    uint8_t reserved[4];
} screendoc_read;

typedef struct screendoc_press {
    const char *name;
    const char *const *takes;
    const char *word;
    const char *says;
    const char *shown;
    uint16_t take_count;
    bool names_screen;
    uint8_t may_count;
    uint32_t money;
    bool fields;
    uint8_t reserved[7];
} screendoc_press;

typedef struct screendoc_rules {
    const screendoc_read *reads;
    const rows_closed *closed;
    const screendoc_press *presses;
    const screendoc_parameter *parameters;
    const char *const *links;
    uint16_t read_count;
    uint16_t closed_count;
    uint16_t press_count;
    uint16_t parameter_count;
    uint16_t link_count;
    bool moves;
    uint8_t reserved[5];
} screendoc_rules;

typedef struct screendoc_marks {
    uint64_t columns[SCREENDOC_COLUMNS_MAX / SCREENDOC_MARK_BITS];
    uint64_t lists;
} screendoc_marks;

typedef struct screendoc_source {
    const json_value_t *value;
    const screendoc_read *read;
    core_str_t name;
    screendoc_marks shown;
} screendoc_source;

typedef enum {
    SCREENDOC_TOP = 0,
    SCREENDOC_ROW = 1,
    SCREENDOC_LINE = 2
} screendoc_scope;

typedef struct screendoc_part {
    const json_value_t *value;
    const rows_table *table;
    core_str_t name;
    uint32_t shape;
    uint32_t scope;
    uint32_t depth;
    uint32_t button;
    uint32_t source;
    uint32_t form;
    bool placed;
    bool spare;
    uint8_t reserved[2];
} screendoc_part;

typedef struct screendoc_feed {
    const json_value_t *data;
    uint8_t rows[SCREENDOC_SOURCES_MAX];
} screendoc_feed;

typedef struct screendoc_stop {
    const json_value_t *part;
    const json_value_t *row;
    const json_value_t *ids;
    const json_value_t *list;
    size_t next;
    size_t end;
    size_t row_index;
    uint32_t child;
    uint32_t source;
    uint32_t list_source;
    uint32_t width;
    uint32_t weights;
    uint32_t cards;
    uint32_t rows;
    bool button;
    bool hidden;
    uint8_t reserved[2];
} screendoc_stop;

typedef struct screendoc_walk {
    const screendoc_feed *feed;
    screendoc_stop stops[SCREENDOC_DEPTH_MAX + 1];
    uint64_t looked;
    uint32_t depth;
    bool begun;
    uint8_t reserved[3];
} screendoc_walk;

typedef struct screendoc {
    screendoc_part parts[SCREENDOC_PARTS_MAX];
    screendoc_source sources[SCREENDOC_SOURCES_MAX];
    screendoc_walk walk;
    core_str_t title;
    core_str_t icon;
    unsigned char folded[SCREENDOC_WORDS_MAX];
    uint32_t order[SCREENDOC_PARTS_MAX];
    uint32_t part_count;
    uint32_t source_count;
} screendoc;

typedef struct screendoc_input {
    core_str_t text;
    core_str_t screen;
    const screendoc_rules *rules;
    core_arena_t *arena;
} screendoc_input;

__attribute__((warn_unused_result)) uint32_t screendoc_part_named(const screendoc *doc, core_str_t name);
__attribute__((warn_unused_result)) bool screendoc_rules_sound(const screendoc_rules *rules);
__attribute__((warn_unused_result)) bool screendoc_text_stands(const json_value_t *part);
__attribute__((warn_unused_result)) bool screendoc_name_sound(core_str_t name, size_t most);
__attribute__((warn_unused_result)) core_str_t screendoc_link_of(const json_value_t *action);
__attribute__((warn_unused_result)) bool screendoc_shows_column(const screendoc_source *source, uint32_t column);
__attribute__((warn_unused_result)) bool screendoc_shows_list(const screendoc_source *source, uint32_t list);
__attribute__((warn_unused_result)) bool screendoc_check(screendoc *doc, const screendoc_input *input, core_buf_t *reasons);
__attribute__((warn_unused_result)) size_t screendoc_drawn(screendoc *doc, const screendoc_feed *feed);
__attribute__((warn_unused_result)) size_t screendoc_stored(screendoc *doc, const screendoc_feed *feed);
extern const char screendoc_answers[];
extern const char screendoc_form[];
__attribute__((warn_unused_result)) size_t screendoc_computed(screendoc *doc, const screendoc_feed *feed);
void screendoc_found(screendoc *doc, const screendoc_feed *feed, core_str_t read, uint64_t found[SCREENDOC_SOURCES_MAX]);

#endif
