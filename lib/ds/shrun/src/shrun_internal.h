#ifndef LIB_DS_SHRUN_SRC_SHRUN_INTERNAL_H
#define LIB_DS_SHRUN_SRC_SHRUN_INTERNAL_H

#include "lib/ds/shrun/shrun.h"

enum {
    SHRUN_ACTIVE_LIMIT = 8,
    SHRUN_NOTE_LIMIT = 1024,
    SHRUN_WALK_LIMIT = 512,
    SHRUN_DIGITS_ROOM = 24,
    SHRUN_ESCAPED_SIGN = sizeof "\\*" - 1
};

typedef struct shrun_limit {
    uint16_t end;
    uint16_t back;
} shrun_limit;

typedef struct shrun_way {
    size_t depth;
    uint16_t spot;
    shrun_limit limits[SHLINE_DEPTH + 2];
} shrun_way;

__attribute__((warn_unused_result)) bool shrun_other(shrun *run);
__attribute__((warn_unused_result)) bool shrun_stop(shrun *run, const char *reason);
__attribute__((warn_unused_result)) bool shrun_stop_behind(shrun *run);
void shrun_spend(shrun *run, size_t cost);
__attribute__((warn_unused_result)) shrun_input *shrun_input_of(shrun *run, const shrun_frame *frame);
__attribute__((warn_unused_result)) core_str_t shrun_capture_text(const shrun *run, size_t sink);
__attribute__((warn_unused_result)) bool shrun_put(shrun *run, size_t sink, core_str_t text);
__attribute__((warn_unused_result)) bool shrun_write_sink(shrun *run, int8_t sink, core_str_t text);
void shrun_turn_over(shrun *run, shrun_frame *frame);
__attribute__((warn_unused_result)) bool shrun_take_input(shrun *run, shrun_frame *frame, core_str_t text, bool is_file);
__attribute__((warn_unused_result)) bool shrun_open_capture(shrun *run, core_str_t path, bool append, int8_t *sink);

__attribute__((warn_unused_result)) bool shrun_push(shrun *run, uint16_t node, const shrun_frame *parent);
__attribute__((warn_unused_result)) bool shrun_close(shrun *run);
__attribute__((warn_unused_result)) bool shrun_step(shrun *run);
__attribute__((warn_unused_result)) bool shrun_list_step(shrun *run, shrun_frame *frame);
__attribute__((warn_unused_result)) bool shrun_pipe_step(shrun *run, shrun_frame *frame);
__attribute__((warn_unused_result)) bool shrun_refused(shrun *run, shrun_frame *frame);
__attribute__((warn_unused_result)) bool shrun_group_step(shrun *run, shrun_frame *frame);
__attribute__((warn_unused_result)) bool shrun_for_step(shrun *run, shrun_frame *frame);
__attribute__((warn_unused_result)) bool shrun_if_step(shrun *run, shrun_frame *frame);
__attribute__((warn_unused_result)) bool shrun_command_step(shrun *run, shrun_frame *frame);
__attribute__((warn_unused_result)) bool shrun_open_redirects(shrun *run, shrun_frame *frame);

void shrun_way_begin(const shrun *run, shrun_way *way, uint16_t word);
__attribute__((warn_unused_result)) bool shrun_way_next(const shrun *run, shrun_way *way, uint16_t *piece);
__attribute__((warn_unused_result)) bool shrun_next_choice(shrun *run, uint16_t word);
__attribute__((warn_unused_result)) bool shrun_is_active(core_str_t part);
__attribute__((warn_unused_result)) bool shrun_match(core_str_t pattern, core_str_t name);
__attribute__((warn_unused_result)) bool shrun_match_bytes(const char *pattern, size_t plen, const char *name, size_t nlen);
__attribute__((warn_unused_result)) bool shrun_literal_put(shrun *run, core_str_t pattern);
__attribute__((warn_unused_result)) bool shrun_add_word(shrun *run, core_str_t text);
__attribute__((warn_unused_result)) bool shrun_add_letter(shrun *run, char byte);
__attribute__((warn_unused_result)) bool shrun_text_add(shrun *run, core_str_t text);
__attribute__((warn_unused_result)) bool shrun_text_byte(shrun *run, char byte);
__attribute__((warn_unused_result)) bool shrun_text_guarded(shrun *run, core_str_t text);
__attribute__((warn_unused_result)) bool shrun_text_status(shrun *run, uint8_t status);
__attribute__((warn_unused_result)) bool shrun_node_text(shrun *run, uint16_t node);
__attribute__((warn_unused_result)) bool shrun_expand_word(shrun *run, uint16_t word, uint32_t limit);
__attribute__((warn_unused_result)) bool shrun_glob(shrun *run, core_str_t pattern, uint32_t limit);

__attribute__((warn_unused_result)) bool shrun_value_find(const shrun *run, core_str_t name, core_str_t *out);
__attribute__((warn_unused_result)) bool shrun_value_set(shrun *run, core_str_t name, core_str_t value);
__attribute__((warn_unused_result)) bool shrun_value_forbidden(core_str_t name);
void shrun_value_rewind(shrun *run, uint8_t mark);

void shrun_tree_init(shrun *run);
__attribute__((warn_unused_result)) const treerows_row *shrun_overlay_row(const treerows_overlay *overlay, core_str_t path);
__attribute__((warn_unused_result)) bool shrun_tree_look(shrun *run, core_str_t path, treerows_entry *entry);
__attribute__((warn_unused_result)) bool shrun_tree_emptied(shrun *run, core_str_t path);
__attribute__((warn_unused_result)) bool shrun_tree_open_has(const shrun *run, core_str_t path);
__attribute__((warn_unused_result)) bool shrun_tree_open_busy(shrun *run, core_str_t path);
__attribute__((warn_unused_result)) bool shrun_tree_folder_has(const shrun *run, core_str_t path);
__attribute__((warn_unused_result)) bool shrun_tree_add_folder(shrun *run, core_str_t path);
__attribute__((warn_unused_result)) bool shrun_tree_path(shrun *run, core_str_t word, char out[TREEROWS_PATH_ROOM], size_t *length);
__attribute__((warn_unused_result)) int32_t shrun_tree_order(core_str_t left, core_str_t right);
__attribute__((warn_unused_result)) bool shrun_tree_is_link(const treerows_row *row);
__attribute__((warn_unused_result)) bool shrun_tree_caller_file(const shrun *run, core_str_t path);
__attribute__((warn_unused_result)) bool shrun_tree_caller_step(const shrun *run, core_str_t folder, size_t skip_len, treerows_entry *entry);
__attribute__((warn_unused_result)) bool shrun_tree_caller_visible(shrun *run, core_str_t folder, treerows_entry entry, bool *visible);
__attribute__((warn_unused_result)) bool shrun_tree_next_overlay(const shrun *run, core_str_t folder, const treerows_cursor *from, treerows_entry *entry);
__attribute__((warn_unused_result)) bool shrun_tree_next_caller(shrun *run, core_str_t folder, const treerows_cursor *from, treerows_entry *entry);

__attribute__((warn_unused_result)) treerows_mode shrun_mode_of(uint8_t raw);
__attribute__((warn_unused_result)) bool shrun_change_file(shrun *run, core_str_t path, treerows_mode mode, core_str_t content);
__attribute__((warn_unused_result)) bool shrun_change_append(shrun *run, core_str_t path, treerows_mode mode, core_str_t added);
__attribute__((warn_unused_result)) bool shrun_change_gone(shrun *run, core_str_t path, treerows_mode mode);
__attribute__((warn_unused_result)) bool shrun_change_take(shrun *run, const shrun_change *change, core_str_t word);
void shrun_change_drop_unused(shrun *run);
__attribute__((warn_unused_result)) bool shrun_change_close_capture(shrun *run, const shrun_capture *capture);

#endif
