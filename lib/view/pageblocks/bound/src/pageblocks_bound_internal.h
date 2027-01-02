#ifndef LIB_VIEW_PAGEBLOCKS_BOUND_SRC_PAGEBLOCKS_BOUND_INTERNAL_H
#define LIB_VIEW_PAGEBLOCKS_BOUND_SRC_PAGEBLOCKS_BOUND_INTERNAL_H

#include "lib/view/pageblocks/bound/pageblocks_bound.h"

enum { BIND_PRESS_BITS = 32, BIND_MEMBER_OVERHEAD = 4u };

typedef struct pageblocks_row_list {
    const rows_table *table;
    const uint64_t *columns;
    uint32_t shape;
    uint32_t classes;
} pageblocks_row_list;

typedef struct pageblocks_bind_form {
    const rows_table *table;
    const screendoc_press *press;
    const uint64_t *columns;
    uint32_t shape;
    uint32_t classes;
    uint64_t list_bytes;
} pageblocks_bind_form;

__attribute__((warn_unused_result)) bool pageblocks_settings_sound(const pageblocks_part *part);
__attribute__((warn_unused_result)) bool pageblocks_setting_fits(const pageblocks_part *part, const char *parameter, const face_argument *argument);
__attribute__((warn_unused_result)) const screendoc_press *pageblocks_press_named(const screendoc_rules *rules, core_str_t name);
__attribute__((warn_unused_result)) bool pageblocks_field_place(const screendoc_press *press, core_str_t name, uint32_t *field);
__attribute__((warn_unused_result)) bool pageblocks_row_kind_fits(const screendoc_press *press, uint32_t field, uint8_t kind);
__attribute__((warn_unused_result)) bool pageblocks_form_entry(pageblocks_bind_form *form, core_str_t key, const json_value_t *given);
__attribute__((warn_unused_result)) const screendoc_press *pageblocks_asked_press(const screendoc_rules *rules, const screendoc_part *part,
                                                                                  const json_value_t **context);
__attribute__((warn_unused_result)) bool pageblocks_row_list_ok(pageblocks_row_list *info, core_str_t path, uint64_t *bytes);
__attribute__((warn_unused_result)) bool pageblocks_row_button_lists(const screendoc_rules *rules, const screendoc_part *part);
__attribute__((warn_unused_result)) bool pageblocks_row_input_ok(const screendoc *doc, const screendoc_part *input, const uint64_t *columns);
__attribute__((warn_unused_result)) bool pageblocks_row_button_no_signin(const screendoc_rules *rules, const rows_table *table,
                                                                        const screendoc_part *button);
__attribute__((warn_unused_result)) uint64_t pageblocks_row_context_total(const screendoc *doc, const screendoc_part *button,
                                                                          const screendoc_press *press, uint64_t lists_bytes);
__attribute__((warn_unused_result)) bool pageblocks_nested_input_bound(const screendoc *doc, const screendoc_rules *rules, const screendoc_part *input,
                                                                      const uint64_t *columns);
__attribute__((warn_unused_result)) bool pageblocks_button_place_ok(pageblocks_bound *bound, const screendoc *doc, const screendoc_part *button);

#endif
