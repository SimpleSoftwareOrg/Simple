#ifndef TOOLS_MEASURE_PARTS_MEASUREPARTS_H
#define TOOLS_MEASURE_PARTS_MEASUREPARTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"

enum {
    MEASUREPARTS_NAME_MOST = 48,
    MEASUREPARTS_FOLDER_MOST = 127,
    MEASUREPARTS_SCREENS = 512,
    MEASUREPARTS_ELEMENTS = 8192,
    MEASUREPARTS_REFUSALS = 32,
    MEASUREPARTS_LINE_MOST = 65535,
    MEASUREPARTS_ARENA_BYTES = 8388608
};

typedef enum {
    MEASUREPARTS_GOOD = 0,
    MEASUREPARTS_E_JSON,
    MEASUREPARTS_E_SHAPE,
    MEASUREPARTS_E_LONG,
    MEASUREPARTS_E_ROOM,
    MEASUREPARTS_E_FOLDER,
    MEASUREPARTS_E_FORM
} measureparts_fault;

typedef enum {
    MEASUREPARTS_FINE = 0,
    MEASUREPARTS_EMPTY,
    MEASUREPARTS_TOO_LONG,
    MEASUREPARTS_DIGIT,
    MEASUREPARTS_SIGN,
    MEASUREPARTS_BAD_TYPE,
    MEASUREPARTS_TWO_TYPES,
    MEASUREPARTS_TWO_FOLDERS,
    MEASUREPARTS_SCREENS_CLASH,
    MEASUREPARTS_ELEMENTS_CLASH
} measureparts_why;

typedef struct measureparts_answer {
    measureparts_fault fault;
    uint32_t line;
} measureparts_answer;

typedef struct measureparts_screen {
    uint32_t number;
    char name[MEASUREPARTS_NAME_MOST + 1];
    char folder[MEASUREPARTS_FOLDER_MOST + 1];
    uint8_t reserved[3];
} measureparts_screen;

typedef struct measureparts_row {
    uint32_t screen;
    uint32_t number;
    char name[MEASUREPARTS_NAME_MOST + 1];
    char type[MEASUREPARTS_NAME_MOST + 1];
    bool pressed;
    uint8_t reserved;
} measureparts_row;

typedef struct measureparts_refusal {
    measureparts_why why;
    char screen[MEASUREPARTS_NAME_MOST + 1];
    char element[MEASUREPARTS_NAME_MOST + 1];
    char other[MEASUREPARTS_NAME_MOST + 1];
    uint8_t reserved;
} measureparts_refusal;

typedef struct measureparts_list {
    uint32_t screen_count;
    uint32_t row_count;
    uint32_t refusal_count;
    bool more_refusals;
    uint8_t reserved[3];
    measureparts_screen screens[MEASUREPARTS_SCREENS];
    measureparts_row rows[MEASUREPARTS_ELEMENTS];
    uint16_t order[MEASUREPARTS_ELEMENTS];
    measureparts_refusal refusals[MEASUREPARTS_REFUSALS];
} measureparts_list;

typedef struct measureparts_out {
    void *context;
    bool (*write)(void *context, const char *text, size_t length);
} measureparts_out;

uint32_t measureparts_number(core_str_t name);
void measureparts_begin(measureparts_list *list);
measureparts_answer measureparts_read_screens(measureparts_list *list, core_arena_t *arena, core_str_t folder, core_str_t text);
measureparts_answer measureparts_read_list(measureparts_list *list, core_str_t text);
bool measureparts_write(const measureparts_list *list, const measureparts_out *out);
bool measureparts_write_refusals(const measureparts_list *list, const measureparts_out *out);
bool measureparts_write_changes(const measureparts_list *before, const measureparts_list *after, const measureparts_out *out);

#endif
