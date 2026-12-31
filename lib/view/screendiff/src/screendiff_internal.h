#ifndef LIB_VIEW_SCREENDIFF_SRC_SCREENDIFF_INTERNAL_H
#define LIB_VIEW_SCREENDIFF_SRC_SCREENDIFF_INTERNAL_H

#include "lib/base/core/narrow.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screendiff/screendiff.h"

enum { DIFF_PLACES = 48 };

typedef struct diff_tree {
    const json_value_t *list;
    const json_value_t *base;
    core_str_t names[DIFF_PLACES];
    uint32_t count;
    uint8_t reserved[4];
} diff_tree;

typedef struct diff_label {
    const json_value_t *part;
    core_str_t words;
    bool computed;
    uint8_t reserved[7];
} diff_label;

typedef struct diff_labels {
    diff_label before;
    diff_label after;
} diff_labels;

typedef struct diff_told {
    const json_value_t *part;
    const char *prefix;
} diff_told;

typedef struct diff_rooms {
    diff_told *told;
    diff_tree before;
    diff_tree after;
} diff_rooms;

typedef struct diff_work {
    const screendiff_ask *ask;
    screendiff *found;
    core_arena_t *arena;
    diff_rooms *rooms;
    const char *prefix;
    core_str_t name;
    core_str_t about;
    core_str_t small;
    core_str_t block;
    const char *noun;
    uint32_t told_count;
    bool full;
    uint8_t reserved[3];
} diff_work;

typedef struct diff_pair {
    const json_value_t *before;
    const json_value_t *after;
} diff_pair;

typedef struct diff_deed_place {
    diff_pair list;
    diff_pair base;
    bool borrowed;
    uint8_t reserved[7];
} diff_deed_place;

typedef struct diff_side {
    const json_value_t *list;
    const json_value_t *base;
    core_str_t *names;
    bool *stands;
    uint32_t *open;
    uint32_t count;
    uint32_t open_count;
} diff_side;

typedef struct diff_stands {
    diff_side before;
    diff_side after;
} diff_stands;

typedef enum { DIFF_ALONE = 0, DIFF_NOWHERE, DIFF_STAYS, DIFF_CAME, DIFF_LEFT } diff_stand;

typedef enum { DIFF_ALWAYS = 0, DIFF_NEVER, DIFF_UNDER, DIFF_SHOWN_KINDS } diff_shown;

typedef struct diff_said {
    core_str_t now;
    core_str_t was;
    core_str_t key;
} diff_said;

typedef struct diff_row {
    const char *key;
    const char *both;
    const char *set;
    const char *gone;
} diff_row;

typedef struct diff_rows {
    const diff_row *rows;
    const char *told;
    const char *other;
    uint32_t count;
    uint8_t reserved[4];
} diff_rows;

__attribute__((warn_unused_result)) bool diff_same(diff_work *work, const diff_pair *pair);
__attribute__((warn_unused_result)) bool diff_empty(const json_value_t *value);
__attribute__((warn_unused_result)) const json_value_t *diff_get(const json_value_t *object, const char *key);
__attribute__((warn_unused_result)) diff_pair diff_member(const diff_pair *pair, const char *key);
__attribute__((warn_unused_result)) core_str_t diff_string(const json_value_t *value);
__attribute__((warn_unused_result)) core_str_t diff_text(const json_value_t *object, const char *key);
__attribute__((warn_unused_result)) const json_value_t *diff_named(const json_value_t *list, const char *key, core_str_t name);
__attribute__((warn_unused_result)) bool diff_listed(const char *list, core_str_t wanted);

void diff_say(diff_work *work, const char *form, const diff_said *said);
void diff_say_once(diff_work *work, const char *form, const diff_said *said);
__attribute__((warn_unused_result)) void *diff_take(diff_work *work, size_t bytes, size_t align);
__attribute__((warn_unused_result)) bool diff_room(diff_work *work, core_buf_t *out);
__attribute__((warn_unused_result)) core_str_t diff_value(diff_work *work, const json_value_t *value);
__attribute__((warn_unused_result)) core_str_t diff_spaced(diff_work *work, core_str_t name);
__attribute__((warn_unused_result)) core_str_t diff_title(diff_work *work, const screendiff_name *wanted);
__attribute__((warn_unused_result)) core_str_t diff_who(diff_work *work, const json_value_t *root);
__attribute__((warn_unused_result)) diff_said diff_middle(core_str_t now, core_str_t was, bool always);

void diff_tell(diff_work *work, const diff_row *row, const diff_pair *pair);
void diff_fields(diff_work *work, const diff_rows *rows, const diff_pair *pair);
void diff_people(diff_work *work, const char *form, const diff_pair *pair);
void diff_order(diff_work *work, const char *form, const char *key, const diff_pair *lists);

void diff_page(diff_work *work, const diff_pair *pair);
void diff_entries(diff_work *work, const diff_pair *pair);
void diff_entries_gone(diff_work *work, const diff_pair *pair);
void diff_block(diff_work *work, const diff_pair *pair);
void diff_sources(diff_work *work, const diff_pair *pair);
void diff_deeds(diff_work *work, const diff_pair *pair);
void diff_parts(diff_work *work, const diff_pair *pair);
void diff_deed(diff_work *work, const diff_deed_place *place, const diff_pair *part);
void diff_deed_stood(diff_work *work, const diff_deed_place *place, const diff_stands *stands, core_str_t name);
__attribute__((warn_unused_result)) core_str_t diff_deed_words(diff_work *work, const json_value_t *part);
__attribute__((warn_unused_result)) core_str_t diff_when(diff_work *work, const json_value_t *condition);
void diff_conditions(diff_work *work, const diff_pair *part);
void diff_stays(diff_work *work, const diff_deed_place *place, const diff_stands *stands);
__attribute__((warn_unused_result)) diff_shown diff_shown_of(const json_value_t *condition);
__attribute__((warn_unused_result)) const json_value_t *diff_check(const json_value_t *checks);
__attribute__((warn_unused_result)) bool diff_others(const diff_work *work);

__attribute__((warn_unused_result)) bool diff_any_deed(const diff_pair *part);
__attribute__((warn_unused_result)) diff_labels diff_labels_read(diff_work *work, const diff_deed_place *place, const diff_pair *part);
void diff_about(diff_work *work, const diff_labels *labels, const diff_pair *part);
void diff_about_nobody(diff_work *work);

__attribute__((warn_unused_result)) diff_pair diff_part(const diff_deed_place *place, core_str_t name);
__attribute__((warn_unused_result)) bool diff_child(const json_value_t *part, size_t index, core_str_t *name);
void diff_tree_walk(diff_tree *tree, const json_value_t *part);
__attribute__((warn_unused_result)) const json_value_t *diff_tree_part(const diff_tree *tree, uint32_t index);
__attribute__((warn_unused_result)) diff_label diff_label_of(const diff_tree *tree, const json_value_t *part);
__attribute__((warn_unused_result)) const char *diff_noun(const diff_tree *tree, const json_value_t *part);
void diff_called(diff_work *work, const diff_labels *labels, const diff_pair *part);
void diff_called_inside(diff_work *work, const diff_deed_place *place, const diff_labels *labels);

__attribute__((warn_unused_result)) bool diff_stands_read(diff_work *work, const diff_deed_place *place, diff_stands *stands);
__attribute__((warn_unused_result)) diff_stand diff_stand_of(const diff_stands *stands, core_str_t name);

__attribute__((warn_unused_result)) bool diff_told_room(diff_work *work, const diff_pair *pair);
__attribute__((warn_unused_result)) bool diff_is_told(const diff_work *work, const json_value_t *part);
void diff_mark_told(diff_work *work, const json_value_t *part);
void diff_words(diff_work *work, const diff_pair *part);
void diff_computed(diff_work *work, const diff_pair *text);

#endif
