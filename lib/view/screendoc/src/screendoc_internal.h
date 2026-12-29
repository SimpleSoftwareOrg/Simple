#ifndef LIB_VIEW_SCREENDOC_SRC_SCREENDOC_INTERNAL_H
#define LIB_VIEW_SCREENDOC_SRC_SCREENDOC_INTERNAL_H

#include "lib/view/screendoc/kinds/screendoc_kinds.h"
#include "lib/view/screendoc/screendoc.h"

extern const screendoc_press screendoc_moves[];
extern const uint32_t screendoc_move_count;

typedef struct screendoc_compute screendoc_compute;

typedef struct screendoc_judge {
    screendoc *doc;
    screendoc_compute *compute;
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

typedef core_str_t (*screendoc_name_at)(const void *list, uint32_t index);

typedef struct screendoc_names {
    screendoc_name_at named;
    const void *list;
    uint32_t count;
    uint8_t reserved[4];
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

void screendoc_say(screendoc_judge *judge, screendoc_where where, const char *words);
void screendoc_refuse(screendoc_judge *judge, screendoc_where where, const screendoc_reason *reason);
void screendoc_refuse_byte(screendoc_judge *judge, screendoc_where where, size_t byte);
void screendoc_refuse_range(screendoc_judge *judge, screendoc_where where, uint32_t least, uint32_t most);
__attribute__((warn_unused_result)) screendoc_where screendoc_at(const char *what);
__attribute__((warn_unused_result)) screendoc_names screendoc_names_text(const char *const *list, uint32_t count);
__attribute__((warn_unused_result)) screendoc_names screendoc_names_reads(const screendoc_rules *rules);
__attribute__((warn_unused_result)) screendoc_names screendoc_names_presses(const screendoc_rules *rules);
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

void screendoc_about(screendoc_judge *judge, const json_value_t *root);
void screendoc_source_judge(screendoc_judge *judge, screendoc_source *source);
void screendoc_argument_judge(screendoc_judge *judge, screendoc_where where, const screendoc_argument *argument, const json_value_t *given);
__attribute__((warn_unused_result)) const screendoc_source *screendoc_source_named(const screendoc *doc, core_str_t name);

void screendoc_mark_shown(screendoc_source *source, const rows_field *column, const rows_list *list);

__attribute__((warn_unused_result)) const screendoc_kind *screendoc_kind_of(const json_value_t *part);
void screendoc_buttons(screendoc_judge *judge);
__attribute__((warn_unused_result)) const screendoc_press *screendoc_press_named(const screendoc_rules *rules, core_str_t name);
__attribute__((warn_unused_result)) const screendoc_press *screendoc_move_named(core_str_t name);
void screendoc_parts(screendoc_judge *judge, const json_value_t *list);
__attribute__((warn_unused_result)) bool screendoc_forms(screendoc *doc, core_arena_t *arena);
void screendoc_place(const screendoc_spot *spot, const json_value_t *given, const screendoc_column *under);
void screendoc_setting_judge(const screendoc_spot *spot, const screendoc_setting *setting, const json_value_t *given);
__attribute__((warn_unused_result)) screendoc_column screendoc_column_named(const screendoc_spot *spot, core_str_t path);
void screendoc_verbatim(const screendoc_spot *spot);
__attribute__((warn_unused_result)) screendoc_column screendoc_column_inner(const screendoc_spot *spot, core_str_t path, bool inner);
__attribute__((warn_unused_result)) uint32_t screendoc_type(const screendoc_column *column);
__attribute__((warn_unused_result)) bool screendoc_page_fact(core_str_t path);
__attribute__((warn_unused_result)) bool screendoc_compute_begin(screendoc_judge *judge, core_arena_t *arena);
void screendoc_day(const screendoc_spot *spot, const json_value_t *given);
void screendoc_shown_when(const screendoc_spot *spot, const json_value_t *given);
void screendoc_chosen(const screendoc_spot *spot, const screendoc_setting *setting, const json_value_t *given);
void screendoc_words(const screendoc_spot *spot, const json_value_t *given);
void screendoc_picture(const screendoc_spot *spot, const json_value_t *given);
void screendoc_press_judge(const screendoc_spot *spot, const json_value_t *given);
__attribute__((warn_unused_result)) bool screendoc_field_of(const json_value_t *given, core_str_t *name);
__attribute__((warn_unused_result)) const json_value_t *screendoc_field_input(const screendoc *doc, core_str_t name);
void screendoc_field_judge(const screendoc_spot *spot, const json_value_t *given);
void screendoc_fault_judge(const screendoc_spot *spot, const json_value_t *given);
void screendoc_written_judge(const screendoc_spot *spot, const json_value_t *given);
void screendoc_takes_judge(const screendoc_spot *spot, const screendoc_press *press, const json_value_t *context);
void screendoc_press_busy(const screendoc_spot *spot);
void screendoc_checks_judge(const screendoc_spot *spot, const json_value_t *given);

typedef struct screendoc_piece {
    core_str_t words;
    core_str_t path;
    bool bound;
    bool open;
    uint8_t reserved[6];
} screendoc_piece;

__attribute__((warn_unused_result)) bool screendoc_piece_next(core_str_t *left, screendoc_piece *piece);
__attribute__((warn_unused_result)) core_str_t screendoc_pattern(const json_value_t *value);
__attribute__((warn_unused_result)) size_t screendoc_piece_letters(core_str_t expression);

enum { SCREENDOC_NO_SOURCE = 255 };

void screendoc_walk_begin(screendoc *doc, const screendoc_feed *feed);
__attribute__((warn_unused_result)) const screendoc_stop *screendoc_walk_next(screendoc *doc);

typedef struct screendoc_size {
    size_t bytes;
    size_t lines;
    size_t letters;
    size_t width;
} screendoc_size;

enum { SCREENDOC_LINE_LETTERS = 40 };

__attribute__((warn_unused_result)) core_str_t screendoc_value_words(const json_value_t *row, core_str_t path);
__attribute__((warn_unused_result)) size_t screendoc_call_letters(const json_value_t *call, const json_value_t *row);
__attribute__((warn_unused_result)) screendoc_size screendoc_words_size(const json_value_t *words, const json_value_t *row, size_t width);

#endif
