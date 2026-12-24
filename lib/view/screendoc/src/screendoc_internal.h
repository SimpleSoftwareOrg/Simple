#ifndef LIB_VIEW_SCREENDOC_SRC_SCREENDOC_INTERNAL_H
#define LIB_VIEW_SCREENDOC_SRC_SCREENDOC_INTERNAL_H

#include "lib/view/screendoc/screendoc.h"

typedef enum {
    SCREENDOC_TOP = 0,
    SCREENDOC_ROW = 1,
    SCREENDOC_LINE = 2
} screendoc_scope;

typedef enum {
    SCREENDOC_WORDS = 1,
    SCREENDOC_PICTURE = 2,
    SCREENDOC_ICON = 3,
    SCREENDOC_CHOICE = 4,
    SCREENDOC_CHILD = 5,
    SCREENDOC_CHILDREN = 6,
    SCREENDOC_PRESS = 7,
    SCREENDOC_NUMBER = 8
} screendoc_setting_kind;

typedef struct screendoc_setting {
    const char *name;
    const char *const *choices;
    uint8_t choice_count;
    uint8_t kind;
    bool needed;
    uint8_t least;
    uint8_t most;
    uint8_t reserved[3];
} screendoc_setting;

typedef struct screendoc_kind {
    const char *name;
    const char *catalog;
    const screendoc_setting *settings;
    uint32_t setting_count;
    uint8_t reserved[4];
} screendoc_kind;

extern const char screendoc_catalog[];
extern const screendoc_kind screendoc_kinds[];
extern const uint32_t screendoc_kind_count;
extern const char *const screendoc_icons[];
extern const uint32_t screendoc_icon_count;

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
    uint32_t shape;
    uint32_t scope;
    uint32_t kind;
    bool list;
    bool known;
    uint8_t reserved[2];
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
screendoc_where screendoc_at(const char *what);
screendoc_names screendoc_names_text(const char *const *list, uint32_t count);
screendoc_names screendoc_names_reads(const screendoc_rules *rules);
screendoc_names screendoc_names_presses(const screendoc_rules *rules);
screendoc_names screendoc_names_arguments(const screendoc_read *read);
screendoc_names screendoc_names_kinds(void);
screendoc_names screendoc_names_settings(const screendoc_kind *kind);
screendoc_names screendoc_names_sources(const screendoc *doc);
screendoc_names screendoc_names_row(const screendoc_part *part);
bool screendoc_names_have(const screendoc_names *names, core_str_t name);
bool screendoc_only(screendoc_judge *judge, screendoc_where where, const json_value_t *value, screendoc_names names);

core_str_t screendoc_text(const json_value_t *value);
const json_value_t *screendoc_get(const json_value_t *value, const char *key);
bool screendoc_within(const json_value_t *value, int32_t least, int32_t most);
bool screendoc_name_sound(core_str_t name, size_t most);
size_t screendoc_letters(core_str_t text);
bool screendoc_is(const json_value_t *part, const char *component);

typedef struct screendoc_letter {
    size_t bytes;
    uint32_t code;
    bool hidden;
    uint8_t reserved[3];
} screendoc_letter;

screendoc_letter screendoc_letter_at(core_str_t text, size_t place);
core_str_t screendoc_folded(screendoc *doc, core_str_t text);
bool screendoc_blank(core_str_t text);
uint32_t screendoc_sign_at(core_str_t folded, size_t place);
bool screendoc_digit(uint32_t letter);
bool screendoc_has_address(core_str_t folded);
bool screendoc_has_telephone(core_str_t folded);
bool screendoc_has_hidden(core_str_t text);
bool screendoc_has_gap(core_str_t text);
void screendoc_literal(screendoc_judge *judge, screendoc_where where, core_str_t text);

void screendoc_about(screendoc_judge *judge, const json_value_t *root);
void screendoc_source_judge(screendoc_judge *judge, screendoc_source *source);
const screendoc_source *screendoc_source_named(const screendoc *doc, core_str_t name);

const screendoc_kind *screendoc_kind_of(const json_value_t *part);
uint32_t screendoc_part_named(const screendoc *doc, core_str_t name);
void screendoc_buttons(screendoc_judge *judge);
const screendoc_press *screendoc_press_named(const screendoc_rules *rules, core_str_t name);
void screendoc_parts(screendoc_judge *judge, const json_value_t *list);
void screendoc_place(const screendoc_spot *spot, const json_value_t *given, const screendoc_column *under);
void screendoc_setting_judge(const screendoc_spot *spot, const screendoc_setting *setting, const json_value_t *given);
screendoc_column screendoc_column_named(const screendoc_spot *spot, core_str_t path);
void screendoc_verbatim(const screendoc_spot *spot);
void screendoc_words(const screendoc_spot *spot, const json_value_t *given);
void screendoc_picture(const screendoc_spot *spot, const json_value_t *given);
void screendoc_press_judge(const screendoc_spot *spot, const json_value_t *given);

typedef struct screendoc_piece {
    core_str_t words;
    core_str_t path;
    bool bound;
    bool open;
    uint8_t reserved[6];
} screendoc_piece;

bool screendoc_piece_next(core_str_t *left, screendoc_piece *piece);
core_str_t screendoc_pattern(const json_value_t *value);

enum { SCREENDOC_NO_SOURCE = 255 };

void screendoc_walk_begin(screendoc *doc, const screendoc_feed *feed);
const screendoc_stop *screendoc_walk_next(screendoc *doc);

typedef struct screendoc_size {
    size_t bytes;
    size_t lines;
    size_t letters;
    size_t width;
} screendoc_size;

enum { SCREENDOC_LINE_LETTERS = 40 };

screendoc_size screendoc_words_size(const json_value_t *words, const json_value_t *row, size_t width);

#endif
