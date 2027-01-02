#ifndef LIB_VIEW_SCREENDOC_JUDGE_SCREENDOC_JUDGE_H
#define LIB_VIEW_SCREENDOC_JUDGE_SCREENDOC_JUDGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/rows/rows.h"
#include "lib/view/screendoc/kinds/screendoc_kinds.h"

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
    SCREENDOC_ROWS_LEAST = 3,
    SCREENDOC_TITLE_MAX = 40,
    SCREENDOC_WORDS_MAX = 16384,
    SCREENDOC_DRAWN_MAX = 380,
    SCREENDOC_CROWD_MAX = 240,
    SCREENDOC_STORED_MAX = 5600,
    SCREENDOC_COMPUTED_MAX = 24576,
    SCREENDOC_SPOKEN_MAX = 5600,
    SCREENDOC_KEPT_MAX = 35840,
    SCREENDOC_SENT_MAX = 57344,
    SCREENDOC_LINES_BEFORE_MAX = 24,
    SCREENDOC_COLUMNS_MAX = 256,
    SCREENDOC_LISTS_MAX = 64,
    SCREENDOC_MARK_BITS = 64,
    SCREENDOC_CHOICES_MAX = 16,
    SCREENDOC_ARGUMENT_BYTES = 64,
    SCREENDOC_PARAMETERS_MAX = 8,
    SCREENDOC_LINKS_MAX = 8, SCREENDOC_LINK_NAME_BYTES = 24,
    SCREENDOC_PAYLOAD_MAX = 16384,
    SCREENDOC_PAYLOAD_ENVELOPE = 256,
    SCREENDOC_LIST_ROWS_MAX = 64,
    SCREENDOC_ROW_CELLS_MAX = 12,
    SCREENDOC_DISPLAY_WORDS_BYTES = 128,
    SCREENDOC_WHOLE_BYTES = 8192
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

typedef struct screendoc_at_once {
    const char *read;
    const char *list;
    const char *words;
    const char *state;
    const char *done;
    const char *done_word;
} screendoc_at_once;

typedef struct screendoc_answer {
    const char *flag;
    const char *when_true;
    const char *when_false;
} screendoc_answer;

typedef struct screendoc_press {
    const char *name;
    const char *const *takes;
    const char *word;
    const char *says;
    const char *shown;
    const screendoc_at_once *at_once;
    const screendoc_answer *answer;
    uint16_t take_count;
    bool names_screen;
    uint8_t may_count;
    uint32_t money;
    uint32_t days;
    uint32_t ids;
    uint32_t lists;
    bool fields;
    uint8_t reserved[3];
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
    screendoc_marks told;
} screendoc_source;

typedef enum {
    SCREENDOC_TOP = 0,
    SCREENDOC_ROW = 1,
    SCREENDOC_LINE = 2
} screendoc_scope;

_Static_assert(SCREENDOC_PARTS_MAX < UINT8_MAX, "screendoc_part.above holds the number of each part, 0 for none");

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
    uint8_t above;
    uint8_t reserved;
} screendoc_part;

typedef struct screendoc_feed {
    const json_value_t *data;
    uint8_t rows[SCREENDOC_SOURCES_MAX];
    bool least;
    uint8_t reserved[7];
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

typedef struct screendoc_compute screendoc_compute;

typedef struct screendoc {
    screendoc_part parts[SCREENDOC_PARTS_MAX];
    screendoc_source sources[SCREENDOC_SOURCES_MAX];
    screendoc_walk walk;
    screendoc_compute *compute;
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
    core_arena_t *scraps;
} screendoc_input;

typedef struct screendoc_judge {
    screendoc *doc;
    const screendoc_rules *rules;
    core_buf_t *reasons;
    core_str_t screen;
    size_t words;
    uint32_t reason_count;
    uint32_t placed;
} screendoc_judge;

typedef struct screendoc_where {
    const char *what;
    core_str_t name;
    core_str_t setting;
} screendoc_where;

typedef enum {
    SCREENDOC_NAMES_TEXT = 1,
    SCREENDOC_NAMES_READS = 2,
    SCREENDOC_NAMES_PARAMETERS = 3,
    SCREENDOC_NAMES_ARGUMENTS = 4,
    SCREENDOC_NAMES_KINDS = 5,
    SCREENDOC_NAMES_SETTINGS = 6,
    SCREENDOC_NAMES_SOURCES = 7,
    SCREENDOC_NAMES_ROW = 8,
    SCREENDOC_NAMES_STATES = 9,
    SCREENDOC_NAMES_PRESSES = 10
} screendoc_names_kind;

typedef struct screendoc_names {
    const void *list;
    uint32_t count;
    uint32_t kind;
} screendoc_names;

typedef struct screendoc_reason {
    const char *before;
    core_str_t given;
    const char *after;
    const char *more;
    screendoc_names names;
    bool close;
    uint8_t reserved[7];
} screendoc_reason;

typedef struct screendoc_column {
    const rows_table *table;
    const rows_field *field;
    uint32_t shape;
    uint32_t scope;
    uint32_t kind;
    uint32_t source;
    bool list;
    bool known;
    uint8_t reserved[6];
} screendoc_column;

typedef struct screendoc_spot {
    screendoc_judge *judge;
    const screendoc_part *part;
    screendoc_where where;
} screendoc_spot;

typedef struct screendoc_piece {
    core_str_t words;
    core_str_t path;
    bool bound;
    bool open;
    uint8_t reserved[6];
} screendoc_piece;

extern const screendoc_press screendoc_moves[];
extern const uint32_t screendoc_move_count;

__attribute__((warn_unused_result)) const screendoc_press *screendoc_move_named(core_str_t name);
__attribute__((warn_unused_result)) screendoc_names screendoc_names_presses(const screendoc_rules *rules);
__attribute__((warn_unused_result)) uint32_t screendoc_part_named(const screendoc *doc, core_str_t name);
__attribute__((warn_unused_result)) bool screendoc_name_sound(core_str_t name, size_t most);
__attribute__((warn_unused_result)) bool screendoc_shows_column(const screendoc_source *source, uint32_t column);
__attribute__((warn_unused_result)) bool screendoc_tells_column(const screendoc_source *source, uint32_t column);
__attribute__((warn_unused_result)) bool screendoc_shows_list(const screendoc_source *source, uint32_t list);
void screendoc_say(screendoc_judge *judge, screendoc_where where, const char *words);
void screendoc_refuse(screendoc_judge *judge, screendoc_where where, const screendoc_reason *reason);
void screendoc_refuse_byte(screendoc_judge *judge, screendoc_where where, size_t byte);
void screendoc_refuse_range(screendoc_judge *judge, screendoc_where where, uint32_t least, uint32_t most);
__attribute__((warn_unused_result)) screendoc_where screendoc_at(const char *what);
__attribute__((warn_unused_result)) core_str_t screendoc_names_at(const screendoc_names *names, uint32_t index);
__attribute__((warn_unused_result)) screendoc_names screendoc_names_states(const rows_field *field);
__attribute__((warn_unused_result)) screendoc_names screendoc_names_text(const char *const *list, uint32_t count);
__attribute__((warn_unused_result)) screendoc_names screendoc_names_reads(const screendoc_rules *rules);
__attribute__((warn_unused_result)) screendoc_names screendoc_names_arguments(const screendoc_read *read);
__attribute__((warn_unused_result)) screendoc_names screendoc_names_parameters(const screendoc_rules *rules);
__attribute__((warn_unused_result)) screendoc_names screendoc_names_kinds(void);
__attribute__((warn_unused_result)) screendoc_names screendoc_names_settings(const screendoc_kind *kind);
__attribute__((warn_unused_result)) screendoc_names screendoc_names_sources(const screendoc *doc);
__attribute__((warn_unused_result)) screendoc_names screendoc_names_row(const screendoc_part *part);
__attribute__((warn_unused_result)) bool screendoc_names_have(const screendoc_names *names, core_str_t name);
__attribute__((warn_unused_result)) bool screendoc_only(screendoc_judge *judge, screendoc_where where, const json_value_t *value, screendoc_names names);
__attribute__((warn_unused_result)) core_str_t screendoc_text(const json_value_t *value);
__attribute__((warn_unused_result)) const json_value_t *screendoc_get(const json_value_t *value, const char *key);
__attribute__((warn_unused_result)) bool screendoc_within(const json_value_t *value, int32_t least, int32_t most);
__attribute__((warn_unused_result)) bool screendoc_is(const json_value_t *part, const char *component);
void screendoc_literal(screendoc_judge *judge, screendoc_where where, core_str_t text);
__attribute__((warn_unused_result)) const screendoc_source *screendoc_source_named(const screendoc *doc, core_str_t name);
void screendoc_mark_shown(screendoc_source *source, const rows_field *column, const rows_list *list);
__attribute__((warn_unused_result)) screendoc_column screendoc_column_named(const screendoc_spot *spot, core_str_t path);
__attribute__((warn_unused_result)) screendoc_column screendoc_column_drawn(const screendoc_spot *spot, core_str_t path);
__attribute__((warn_unused_result)) screendoc_column screendoc_column_inner(const screendoc_spot *spot, core_str_t path, bool inner);
__attribute__((warn_unused_result)) bool screendoc_page_fact(core_str_t path);
void screendoc_picture(const screendoc_spot *spot, const json_value_t *given);
__attribute__((warn_unused_result)) bool screendoc_piece_next(core_str_t *left, screendoc_piece *piece);
__attribute__((warn_unused_result)) core_str_t screendoc_pattern(const json_value_t *value);
typedef struct screendoc_row_cap {
    uint32_t shape;
    uint32_t rows_most;
    const uint64_t *columns;
    uint32_t column_words;
    uint8_t reserved[4];
} screendoc_row_cap;

__attribute__((warn_unused_result)) bool screendoc_row_input_kind(const json_value_t *part);
__attribute__((warn_unused_result)) uint32_t screendoc_shape_field_count(const rows_table *table, uint32_t shape);
__attribute__((warn_unused_result)) uint32_t screendoc_row_field_count(const rows_table *table);
__attribute__((warn_unused_result)) uint32_t screendoc_source_rows_most(const screendoc_source *source);
__attribute__((warn_unused_result)) uint32_t screendoc_list_rows_most(const rows_list *list);
__attribute__((warn_unused_result)) uint64_t screendoc_shape_payload_bytes(const rows_table *table, const screendoc_row_cap *cap);
__attribute__((warn_unused_result)) uint64_t screendoc_row_payload_bytes(const rows_table *table, const uint64_t *columns, uint32_t column_words,
                                                                         uint32_t rows_most);
__attribute__((warn_unused_result)) uint64_t screendoc_context_extra_bytes(const screendoc *doc, const screendoc_part *button,
                                                                           const json_value_t *context, const screendoc_press *press);
void screendoc_row_field_judge(const screendoc_spot *spot, const json_value_t *given);
void screendoc_list_take_judge(const screendoc_spot *spot, const json_value_t *given);
void screendoc_row_forms_judge(screendoc_judge *judge);

#endif
