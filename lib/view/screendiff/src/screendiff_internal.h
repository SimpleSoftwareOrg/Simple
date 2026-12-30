#ifndef LIB_VIEW_SCREENDIFF_SRC_SCREENDIFF_INTERNAL_H
#define LIB_VIEW_SCREENDIFF_SRC_SCREENDIFF_INTERNAL_H

#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screendiff/screendiff.h"

typedef struct diff_work {
    const screendiff_ask *ask;
    screendiff *found;
    core_arena_t *arena;
    const char *prefix;
    core_str_t name;
    core_str_t about;
} diff_work;

typedef struct diff_pair {
    const json_value_t *before;
    const json_value_t *after;
} diff_pair;

typedef struct diff_deed_place {
    diff_pair list;
    diff_pair base;
} diff_deed_place;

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
void diff_block(diff_work *work, const diff_pair *pair);
void diff_sources(diff_work *work, const diff_pair *pair);
void diff_deeds(diff_work *work, const diff_pair *pair);
void diff_parts(diff_work *work, const diff_pair *pair);
void diff_deed(diff_work *work, const diff_deed_place *place, const diff_pair *part);

#endif
