#ifndef LIB_VIEW_FACELIST_SRC_FACE_LIST_INTERNAL_H
#define LIB_VIEW_FACELIST_SRC_FACE_LIST_INTERNAL_H

#include "lib/fmt/jw/jw.h"
#include "lib/view/facelist/face_list.h"

enum {
    FACE_LIST_ROWS_MAX = 40,
    FACE_LIST_NAME_MAX = 32,
    FACE_LIST_CLASS_BITS = 32,
    FACE_LIST_ARROW_WEIGHT = 2,
    FACE_LIST_INSET = 32,
    FACE_LIST_STEP_ONE = 600,
    FACE_LIST_STEP_TWO = 768,
    FACE_LIST_STEP_THREE = 960,
    FACE_LIST_STEP_FOUR = 1200,
    FACE_LIST_TOP_MAX = 2,
    FACE_LIST_ARGS_DEPTH = 8,
    FACE_LIST_ARGS_SCRATCH = 128,
    FACE_LIST_PATH_MAX = 48
};

typedef struct face_list_meta {
    core_str_t name;
    core_str_t read;
    core_str_t arguments;
    core_str_t title;
    core_str_t icon;
    uint32_t rows;
    uint8_t reserved[4];
} face_list_meta;

typedef struct face_list_shape_view {
    const rows_table *table;
    uint16_t shape;
    uint8_t reserved[2];
    uint32_t classes_left_out;
} face_list_shape_view;

typedef struct face_list_phone_pick {
    const rows_field *top[FACE_LIST_TOP_MAX];
    const rows_field *below[FACE_LIST_LINES_MAX];
    uint32_t top_count;
    uint32_t below_count;
    uint32_t total;
    uint8_t reserved[4];
} face_list_phone_pick;

__attribute__((warn_unused_result)) uint32_t face_list_least(uint8_t kind);
__attribute__((warn_unused_result)) uint8_t face_list_weight(uint8_t kind);
__attribute__((warn_unused_result)) bool face_list_has_right(const face_list_plan *plan);
__attribute__((warn_unused_result)) bool face_list_class_left_out(uint32_t classes_left_out, uint8_t class_number);
__attribute__((warn_unused_result)) const rows_field *face_list_pair_value(const rows_table *table, const rows_field *field);
__attribute__((warn_unused_result)) const rows_field *face_list_pair_words(const rows_table *table, const rows_field *field);
__attribute__((warn_unused_result)) bool face_list_text_present(core_str_t text);
__attribute__((warn_unused_result)) bool face_list_check_meta(const face_list_meta *meta);
__attribute__((warn_unused_result)) face_list_meta face_list_ask_meta(const face_list_ask *ask);
void face_list_pick_phone(const face_list_shape_view *view, face_list_phone_pick *pick);
__attribute__((warn_unused_result)) face_list_fault face_list_write_args(json_writer_t *writer, core_str_t arguments);
void face_list_key_str(json_writer_t *writer, const char *key, core_str_t value);
void face_list_key_cstr(json_writer_t *writer, const char *key, const char *value);
void face_list_key_u64(json_writer_t *writer, const char *key, uint64_t value);
void face_list_key_bool(json_writer_t *writer, const char *key, bool value);
void face_list_str(json_writer_t *writer, const char *value);
void face_list_path_binding(json_writer_t *writer, const char *key, const char *path);
void face_list_source_path(char room[FACE_LIST_PATH_MAX], core_str_t name, const char *tail, core_str_t *path);
__attribute__((warn_unused_result)) face_list_fault face_list_write_meta(json_writer_t *writer, const face_list_meta *meta);
void face_list_write_template(json_writer_t *writer, const char *part_id, core_str_t path, const char *child);
void face_list_write_calm(json_writer_t *writer, core_str_t name);
__attribute__((warn_unused_result)) face_list_fault face_list_write_finish(json_writer_t *writer, core_buf_t *out, size_t start, face_list_fault fault);

#endif
