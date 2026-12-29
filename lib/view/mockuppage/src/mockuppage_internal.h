#ifndef LIB_VIEW_MOCKUPPAGE_SRC_MOCKUPPAGE_INTERNAL_H
#define LIB_VIEW_MOCKUPPAGE_SRC_MOCKUPPAGE_INTERNAL_H

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/mockuppage/mockuppage.h"

enum { MOCKUPPAGE_WIDTHS = 4 };

typedef struct mockuppage_part {
    const char *label;
    const char *type;
    const char *key;
    const char *json;
    bool asks;
    uint8_t reserved[7];
} mockuppage_part;

typedef struct mockuppage_pen {
    const mockuppage_page *page;
    a2ui_view_surface_t *out;
    a2ui_view_scratch_t *scratch;
    core_buf_t json;
    json_writer_t writer;
    a2ui_view_rc_t fault;
    uint8_t reserved[4];
} mockuppage_pen;

typedef struct mockuppage_width {
    const char *words;
    uint32_t pixels;
    uint8_t reserved[4];
} mockuppage_width;

__attribute__((warn_unused_result)) core_str_t mockuppage_str(const char *text);
__attribute__((warn_unused_result)) bool mockuppage_is(core_str_t text, const char *other);
void mockuppage_clean(core_buf_t *words, core_str_t text, size_t most);
__attribute__((warn_unused_result)) char mockuppage_letter(uint32_t variant);
__attribute__((warn_unused_result)) uint32_t mockuppage_partner(const mockup_set *set, uint32_t variant);
__attribute__((warn_unused_result)) bool mockuppage_has_pair(const mockuppage_state *state, const mockup_set *set, uint32_t variant);
__attribute__((warn_unused_result)) uint32_t mockuppage_seen_width(const mockuppage_state *state);
__attribute__((warn_unused_result)) bool mockuppage_shows(const mockuppage_state *state, uint32_t variant);
__attribute__((warn_unused_result)) bool mockuppage_is_text(core_str_t text);
__attribute__((warn_unused_result)) bool mockuppage_set_spot(mockuppage_spot *spot, core_str_t part);

__attribute__((warn_unused_result)) const mockuppage_part *mockuppage_part_at(size_t index);
__attribute__((warn_unused_result)) const mockuppage_width *mockuppage_width_at(size_t index);

void mockuppage_begin_part(mockuppage_pen *pen, core_str_t label, const char *type);
void mockuppage_prop(mockuppage_pen *pen, const char *key, core_str_t json);
__attribute__((warn_unused_result)) json_writer_t *mockuppage_open_json(mockuppage_pen *pen);
void mockuppage_set_data(mockuppage_pen *pen, core_str_t path);
void mockuppage_draw_data(mockuppage_pen *pen);
void mockuppage_put_spot(const mockuppage_pen *pen, const mockuppage_spot *spot, core_buf_t *words);

#endif
