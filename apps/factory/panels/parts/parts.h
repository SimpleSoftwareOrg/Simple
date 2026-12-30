#ifndef APPS_FACTORY_PANELS_PARTS_PARTS_H
#define APPS_FACTORY_PANELS_PARTS_PARTS_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/panels/panel/panel_facts.h"
#include "lib/view/panels/panels.h"

enum {
    PARTS_HEAD = 3,
    PARTS_PAIR = 3,
    PARTS_BUTTON = 2,
    PARTS_QUESTION = 8,
    PARTS_LIST_FRAME = 2,
    PARTS_LIST_ROW = 6,
    PARTS_LIST_SAYS = 1,
    PARTS_LIST_BESIDE = 1,
    PARTS_LIST = PARTS_LIST_FRAME + PANEL_LIST_MOST * (PARTS_LIST_ROW + PARTS_LIST_SAYS),
    PARTS_VALUES_MOST = 4
};

typedef enum parts_weight { PARTS_CALM = 0, PARTS_MAIN, PARTS_DESTROYS } parts_weight;

typedef struct parts_look {
    const char *word;
    const char *tone;
} parts_look;

typedef struct parts_value {
    const char *name;
    core_str_t text;
} parts_value;

typedef struct parts_press {
    const char *word;
    const parts_value *values;
    uint32_t count;
    uint8_t reserved[4];
} parts_press;

typedef struct parts_row {
    uint64_t key;
    core_str_t title;
    core_str_t says;
    uint8_t state;
    uint8_t reserved[7];
} parts_row;

typedef void (*parts_fill_fn)(const void *facts, uint32_t index, parts_row *row, core_buf_t *note);

typedef struct parts_rows {
    const void *facts;
    parts_fill_fn fill;
    const char *open;
    uint32_t count;
    uint32_t total;
    bool says;
    bool plain;
    uint8_t reserved[6];
} parts_rows;

typedef struct parts_figure_of {
    const char *one;
    const char *many;
    uint32_t number;
    bool known;
    uint8_t reserved[3];
} parts_figure_of;

typedef struct parts_button_of {
    const char *words;
    parts_press press;
    parts_weight weight;
    uint8_t reserved[4];
} parts_button_of;

typedef struct parts_question_of {
    const char *title;
    core_str_t happens;
    core_str_t stays;
    parts_button_of leave;
    parts_button_of agree;
    uint32_t number;
    bool open;
    uint8_t reserved[3];
} parts_question_of;

__attribute__((warn_unused_result)) const parts_look *parts_look_of(uint8_t state);

__attribute__((warn_unused_result)) uint32_t parts_head(panels_pen *pen, const panel_row *row, const panel_head *head);
__attribute__((warn_unused_result)) uint32_t parts_list(panels_pen *pen, const parts_rows *list);
__attribute__((warn_unused_result)) uint32_t parts_pair(panels_pen *pen, const char *part, const char *name, core_str_t value);
__attribute__((warn_unused_result)) uint32_t parts_figure(panels_pen *pen, const char *part, const char *name, const parts_figure_of *figure);
__attribute__((warn_unused_result)) uint32_t parts_button(panels_pen *pen, const char *part, const parts_button_of *button);
__attribute__((warn_unused_result)) uint32_t parts_question(panels_pen *pen, const parts_question_of *question);

#endif
