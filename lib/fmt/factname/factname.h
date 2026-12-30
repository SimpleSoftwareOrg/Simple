#ifndef LIB_FMT_FACTNAME_FACTNAME_H
#define LIB_FMT_FACTNAME_FACTNAME_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { FACTNAME_BYTES = 128, FACTNAME_TEXT_BYTES = 129, FACTNAME_KEY_BYTES = 32 };

typedef enum factname_line {
    FACTNAME_NO_LINE = 0,
    FACTNAME_LATEST = 1,
    FACTNAME_GOOD = 2,
    FACTNAME_CHANGE = 3
} factname_line;

typedef enum factname_part {
    FACTNAME_SAME = 0,
    FACTNAME_CLUSTER,
    FACTNAME_LIST,
    FACTNAME_WRITER,
    FACTNAME_SYSTEM,
    FACTNAME_NUMBER,
    FACTNAME_PROJECT,
    FACTNAME_LINE,
    FACTNAME_MACHINE,
    FACTNAME_BOOT,
    FACTNAME_PARTS
} factname_part;

typedef struct factname_event {
    uint64_t number;
    uint32_t cluster;
    uint32_t list;
    uint32_t writer;
    uint32_t system;
} factname_event;

typedef struct factname_run {
    factname_event event;
    uint64_t change;
    uint64_t boot;
    uint32_t project;
    uint32_t machine;
    factname_line line;
} factname_run;

__attribute__((warn_unused_result)) bool factname_event_write(char text[FACTNAME_TEXT_BYTES], const factname_event *event);
__attribute__((warn_unused_result)) bool factname_run_write(char text[FACTNAME_TEXT_BYTES], const factname_run *run);
__attribute__((warn_unused_result)) bool factname_event_read(core_str_t text, factname_event *event);
__attribute__((warn_unused_result)) bool factname_run_read(core_str_t text, factname_run *run);
__attribute__((warn_unused_result)) factname_part factname_event_other(const factname_event *left, const factname_event *right);
__attribute__((warn_unused_result)) factname_part factname_run_other(const factname_run *left, const factname_run *right);
__attribute__((warn_unused_result)) bool factname_key(core_str_t name, uint8_t key[FACTNAME_KEY_BYTES]);

#endif
