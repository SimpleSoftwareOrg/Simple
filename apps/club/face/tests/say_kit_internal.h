#ifndef APPS_CLUB_FACE_TESTS_SAY_KIT_INTERNAL_H
#define APPS_CLUB_FACE_TESTS_SAY_KIT_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"

typedef enum { SAY_NONE = 0, SAY_TEXT = 1, SAY_NUMBER = 2, SAY_SWITCH = 3, SAY_LIST = 4 } say_sort;

typedef struct say_value {
    core_str_t text;
    const json_value_t *list;
    int64_t number;
    say_sort sort;
    bool holds;
    uint8_t reserved[3];
} say_value;

typedef struct say_row {
    const json_value_t *root;
    const json_value_t *row;
} say_row;

__attribute__((warn_unused_result)) say_value say_broken(const char *why);
__attribute__((warn_unused_result)) const json_value_t *say_parsed(core_str_t text);
__attribute__((warn_unused_result)) core_buf_t say_place(void);
__attribute__((warn_unused_result)) say_value say_text(core_str_t text);
__attribute__((warn_unused_result)) say_value say_look(const say_row *scene, core_str_t path);
__attribute__((warn_unused_result)) say_value say_compute(const json_value_t *given, const say_row *scene);
__attribute__((warn_unused_result)) say_value say_template(core_str_t pattern, const say_row *scene);
__attribute__((warn_unused_result)) say_value say_date(say_value moment, core_str_t pattern);

#endif
