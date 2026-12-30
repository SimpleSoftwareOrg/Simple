#ifndef APPS_CLUB_FACE_TESTS_SAY_KIT_INTERNAL_H
#define APPS_CLUB_FACE_TESTS_SAY_KIT_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"

typedef enum { SAY_NONE = 0, SAY_TEXT = 1, SAY_NUMBER = 2, SAY_SWITCH = 3, SAY_LIST = 4, SAY_LATER = 5 } say_sort;

typedef struct say_value {
    core_str_t text;
    const json_value_t *list;
    int64_t number;
    say_sort sort;
    bool holds;
    uint8_t decimals;
    uint8_t reserved[2];
} say_value;

typedef struct say_row {
    const json_value_t *root;
    const json_value_t *row;
} say_row;

enum { SAY_TAKES = 4 };

typedef struct say_function say_function;

typedef struct say_call {
    const say_function *function;
    const json_value_t *takes;
    const json_value_t *list;
    const say_row *scene;
    say_value got[SAY_TAKES];
    core_buf_t said;
    size_t step;
    size_t holding;
} say_call;

typedef enum { SAY_GATHERS_NOTHING = 0, SAY_GATHERS_SWITCHES = 1, SAY_GATHERS_TEXTS = 2 } say_gathers;

struct say_function {
    const char *name;
    const char *takes[SAY_TAKES];
    say_value (*rule)(const say_call *call);
    say_gathers gathers;
    uint32_t reserved;
};

void say_wrong(const char *why);
__attribute__((warn_unused_result)) say_value say_broken(const char *why);
__attribute__((warn_unused_result)) const json_value_t *say_parsed(core_str_t text);
__attribute__((warn_unused_result)) core_buf_t say_place(void);
__attribute__((warn_unused_result)) const json_value_t *say_get(const json_value_t *part, const char *key);
__attribute__((warn_unused_result)) say_value say_text(core_str_t text);
__attribute__((warn_unused_result)) say_value say_plain(const json_value_t *given);
__attribute__((warn_unused_result)) say_value say_look(const say_row *scene, core_str_t path);
__attribute__((warn_unused_result)) const say_function *say_function_named(core_str_t name);
__attribute__((warn_unused_result)) say_value say_ruled(const say_call *call);
__attribute__((warn_unused_result)) say_value say_compute(const json_value_t *given, const say_row *scene);
__attribute__((warn_unused_result)) const json_value_t *say_pieces(core_str_t pattern);
__attribute__((warn_unused_result)) say_value say_date(say_value moment, core_str_t pattern);

#endif
