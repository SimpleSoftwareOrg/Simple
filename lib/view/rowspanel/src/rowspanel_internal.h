#ifndef LIB_VIEW_ROWSPANEL_SRC_ROWSPANEL_INTERNAL_H
#define LIB_VIEW_ROWSPANEL_SRC_ROWSPANEL_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/view/rowspanel/rowspanel.h"

typedef struct rowspanel_look {
    const char *sign;
    const char *tone;
    uint32_t group;
    bool needs_word;
    uint8_t reserved[3];
} rowspanel_look;

typedef struct rowspanel_work {
    panels_pen *pen;
    const rowspanel_list *list;
    rowspanel_room *room;
    uint32_t shown;
    bool old;
    uint8_t reserved[3];
} rowspanel_work;

__attribute__((warn_unused_result)) rowspanel_look rowspanel_look_of(const rowspanel_list *list, rowspanel_state state);
__attribute__((warn_unused_result)) rowspanel_look rowspanel_row_look(const rowspanel_work *work, const rowspanel_row *row);
__attribute__((warn_unused_result)) rowspanel_look rowspanel_head_look(const rowspanel_work *work);
__attribute__((warn_unused_result)) bool rowspanel_is_old(const rowspanel_news *news);
__attribute__((warn_unused_result)) uint32_t rowspanel_pick(const rowspanel_list *list, uint32_t *picked);
__attribute__((warn_unused_result)) bool rowspanel_sound(const rowspanel_list *list);
void rowspanel_clean(core_str_t text, size_t most, core_buf_t *line);
__attribute__((warn_unused_result)) core_str_t rowspanel_label(const rowspanel_list *list, const rowspanel_row *row);
__attribute__((warn_unused_result)) core_str_t rowspanel_rows_json(const rowspanel_work *work);
__attribute__((warn_unused_result)) core_str_t rowspanel_more_json(const rowspanel_work *work);
__attribute__((warn_unused_result)) core_str_t rowspanel_action_json(const rowspanel_work *work, core_str_t name, bool with_row);
__attribute__((warn_unused_result)) core_str_t rowspanel_path_json(const rowspanel_work *work, const char *path);

#endif
