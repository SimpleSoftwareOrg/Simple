#ifndef LIB_VIEW_SHELL_SRC_SHELL_INTERNAL_H
#define LIB_VIEW_SHELL_SRC_SHELL_INTERNAL_H

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/shell/shell.h"

typedef enum { SHELL_ANY = 0, SHELL_DESK, SHELL_PHONE } shell_form;

typedef struct shell_part {
    const char *label;
    const char *type;
    const char *key;
    const char *json;
    shell_form form;
    uint8_t reserved[4];
} shell_part;

typedef struct shell_pen {
    const shell_page *page;
    a2ui_view_surface_t *out;
    a2ui_view_scratch_t *scratch;
    core_buf_t json;
    json_writer_t writer;
    a2ui_view_rc_t fault;
    uint8_t reserved[4];
} shell_pen;

__attribute__((warn_unused_result)) core_str_t shell_str(const char *text);
__attribute__((warn_unused_result)) bool shell_is(core_str_t text, const char *other);
__attribute__((warn_unused_result)) bool shell_is_name(core_str_t name);
__attribute__((warn_unused_result)) bool shell_is_key(core_str_t key);
void shell_put_clean(core_buf_t *words, core_str_t text, size_t most);

__attribute__((warn_unused_result)) const shell_part *shell_part_at(size_t index);
void shell_begin_part(shell_pen *pen, core_str_t label, const char *type);
void shell_prop(shell_pen *pen, const char *key, core_str_t json);
__attribute__((warn_unused_result)) json_writer_t *shell_open_json(shell_pen *pen);
__attribute__((warn_unused_result)) core_str_t shell_close_json(shell_pen *pen);
void shell_set_data(shell_pen *pen, const char *path);

__attribute__((warn_unused_result)) bool shell_entries_sound(const shell_page *page);
void shell_draw_entries(shell_pen *pen);
void shell_more_words(const shell_page *page, core_buf_t *words);
void shell_draw_data(shell_pen *pen);
void shell_said_words(const shell_page *page, core_buf_t *words);

#endif
