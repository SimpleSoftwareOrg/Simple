#ifndef TOOLS_DESIGN_STUB_SRC_DESIGNSTUB_INTERNAL_H
#define TOOLS_DESIGN_STUB_SRC_DESIGNSTUB_INTERNAL_H

#include "tools/design/stub/designstub.h"

typedef struct designstub_place {
    core_str_t file;
    uint32_t line;
} designstub_place;

typedef struct designstub_msg {
    const char *rule;
    const char *text;
} designstub_msg;

typedef struct designstub_layout_ctx {
    designstub_field *fields;
    uint32_t count;
    uint64_t offset;
    uint32_t max_align;
    designstub_msg err;
} designstub_layout_ctx;

typedef struct designstub_target {
    const char *form;
    const char *folder;
    const char *name;
    uint32_t design;
} designstub_target;

typedef struct designstub_number {
    char text[24];
} designstub_number;

typedef struct designstub_row {
    const char *one_line;
    const char *broken;
} designstub_row;

typedef struct designstub_cli_args {
    const char *folder;
    const char *out_dir;
    core_str_t *figures;
    uint32_t fig_count;
} designstub_cli_args;

void designstub_set_error(designstub_error *error, designstub_place where, designstub_msg msg);
bool designstub_state_error(designstub_state *state, designstub_place where, designstub_msg msg);
designstub_place designstub_file_place(const designstub_state *state, uint32_t file, uint32_t line);

bool designstub_copy_cstr(char *dest, size_t cap, core_str_t src);
void designstub_make_c_name(char *dest, size_t cap, core_str_t name);
void designstub_make_upper(char *dest, size_t cap, core_str_t name);
int designstub_compare(core_str_t left, core_str_t right);
bool designstub_folder_valid(core_str_t folder);
core_str_t designstub_first_word(core_str_t name);

const char *designstub_scalar_ctype(uint8_t scalar);
const char *designstub_scalar_enum(uint8_t scalar);
bool designstub_layout_event(designstub_state *state, uint32_t event_index, designstub_place where, core_str_t spec);
bool designstub_same_layout(const designstub_state *state, uint32_t event_index, core_str_t spec);

bool designstub_add_symbol(designstub_state *state, designstub_place where, const char *symbol);
bool designstub_add_symbols(designstub_state *state, designstub_place where, const char *const *forms, const char *const *words);
bool designstub_add_guard(designstub_state *state, designstub_place where, designstub_target header);

bool designstub_scan_drafts(const designcheck_input_file *files, uint32_t file_count, designstub_state *state);
bool designstub_find_subsystem(designstub_state *state, uint32_t leaf_file, uint32_t *found);
bool designstub_collect_modules(const designcheck_input_file *files, designstub_state *state);
bool designstub_collect_libraries(designstub_state *state);
bool designstub_name_all(designstub_state *state);

void designstub_begin_file(designstub_state *state, designstub_target target, core_buf_t *buf);
void designstub_begin_header(designstub_state *state, designstub_target target, core_buf_t *buf);
bool designstub_finish_file(designstub_state *state, const core_buf_t *buf);
bool designstub_emit_all(const designcheck_input_file *files, designstub_state *state);
bool designstub_emit_subsystem(designstub_state *state, uint32_t subsys_index);
bool designstub_emit_library(designstub_state *state, uint32_t library_index);
designstub_target designstub_of_module(const designstub_module *mod, const char *form);
bool designstub_handles_library(const designstub_state *state, const designstub_module *mod, uint32_t library);
bool designstub_emit_glue(designstub_state *state, uint32_t mod_index);
bool designstub_emit_module(designstub_state *state, uint32_t mod_index, const designcheck_input_file *files);

int designstub_build_folder_again(const char *folder, const designcheck_options *options, designstub_state *state);

void designstub_put_str(core_buf_t *buf, const char *text);
void designstub_fill(core_buf_t *buf, const char *form, const char *const *words);
void designstub_fill_row(core_buf_t *buf, designstub_row row, const char *const *words);
void designstub_make_guard(char *path);
void designstub_join(char *path, designstub_target target);
designstub_number designstub_decimal(uint64_t value);

#endif
