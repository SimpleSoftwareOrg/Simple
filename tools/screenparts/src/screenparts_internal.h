#ifndef TOOLS_SCREENPARTS_SRC_SCREENPARTS_INTERNAL_H
#define TOOLS_SCREENPARTS_SRC_SCREENPARTS_INTERNAL_H

#include <stdint.h>

#include "lib/fmt/jdom/jdom.h"
#include "tools/screenparts/screenparts.h"

typedef enum {
    SCREENPARTS_UNKNOWN = 0,
    SCREENPARTS_WORDS,
    SCREENPARTS_PICTURE,
    SCREENPARTS_ICON,
    SCREENPARTS_CHOICE,
    SCREENPARTS_CHILD,
    SCREENPARTS_CHILDREN,
    SCREENPARTS_PRESS,
    SCREENPARTS_NUMBER,
    SCREENPARTS_FLAG,
    SCREENPARTS_DAY,
    SCREENPARTS_SHOWN,
    SCREENPARTS_FIELD,
    SCREENPARTS_FAULT,
    SCREENPARTS_WRITTEN,
    SCREENPARTS_ROWS,
    SCREENPARTS_POINT,
    SCREENPARTS_AMOUNT,
    SCREENPARTS_STATE
} screenparts_kind;

typedef struct screenparts_job {
    const json_value_t *basic;
    const json_value_t *extra;
    const json_value_t *form;
    const json_value_t *chart;
    const json_value_t *selection;
    core_buf_t *source;
    core_buf_t *fault;
} screenparts_job;

typedef struct screenparts_part {
    core_str_t name;
    const json_value_t *chosen;
    const json_value_t *schema;
    const json_value_t *catalog;
} screenparts_part;

typedef struct screenparts_setting {
    core_str_t name;
    const json_value_t *chosen;
    const json_value_t *schema;
    screenparts_kind kind;
    uint8_t reserved[4];
} screenparts_setting;

const json_value_t *screenparts_get(const json_value_t *value, const char *key);
core_str_t screenparts_text(const json_value_t *value);
bool screenparts_has(const json_value_t *list, core_str_t text);
bool screenparts_fail(const screenparts_job *job, core_str_t part, core_str_t setting, const char *why);

bool screenparts_part_at(const screenparts_job *job, size_t index, screenparts_part *part);
bool screenparts_setting_at(const screenparts_job *job, const screenparts_part *part, size_t index, screenparts_setting *setting);
bool screenparts_needed(const screenparts_job *job, const screenparts_part *part, core_str_t setting);
bool screenparts_complete(const screenparts_job *job, const screenparts_part *part);
bool screenparts_icons_known(const screenparts_job *job);
bool screenparts_takes(const json_value_t *schema, const char *kind);
uint32_t screenparts_least(const screenparts_part *part, const screenparts_setting *setting);

bool screenparts_print(const screenparts_job *job);

#endif
