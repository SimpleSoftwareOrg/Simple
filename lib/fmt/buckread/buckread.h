#ifndef LIB_FMT_BUCKREAD_BUCKREAD_H
#define LIB_FMT_BUCKREAD_BUCKREAD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { BUCKREAD_BYTES = 1048576, BUCKREAD_TARGETS = 4096 };

typedef enum buckread_kind {
    BUCKREAD_LIBRARY = 0,
    BUCKREAD_TEST,
    BUCKREAD_FUZZ,
    BUCKREAD_EMBED,
    BUCKREAD_BINARY,
    BUCKREAD_KINDS
} buckread_kind;

typedef enum buckread_field { BUCKREAD_SRCS = 0, BUCKREAD_HEADERS, BUCKREAD_DEPS, BUCKREAD_EXPORTED_DEPS, BUCKREAD_OTHER } buckread_field;

typedef enum buckread_sort {
    BUCKREAD_TEXT = 0,
    BUCKREAD_PATTERN,
    BUCKREAD_LEFT_OUT,
    BUCKREAD_LABEL,
    BUCKREAD_NUMBER,
    BUCKREAD_TRUTH
} buckread_sort;

typedef struct buckread_item {
    core_str_t text;
    core_str_t cell;
    core_str_t package;
    uint64_t number;
    uint32_t glob;
    buckread_sort sort;
} buckread_item;

typedef struct buckread_argument {
    core_str_t name;
    uint32_t first_item;
    uint32_t item_count;
    uint32_t line;
    buckread_field field;
    bool list;
} buckread_argument;

typedef struct buckread_target {
    core_str_t name;
    uint32_t line;
    uint32_t first_argument;
    uint32_t argument_count;
    buckread_kind kind;
} buckread_target;

typedef struct buckread_named {
    core_str_t name;
    uint32_t first_item;
    uint32_t item_count;
} buckread_named;

typedef struct buckread_memory {
    buckread_target *targets;
    buckread_argument *arguments;
    buckread_item *items;
    buckread_named *names;
    uint32_t target_room;
    uint32_t argument_room;
    uint32_t item_room;
    uint32_t name_room;
} buckread_memory;

typedef enum buckread_code {
    BUCKREAD_READ = 0,
    BUCKREAD_NOT_OURS,
    BUCKREAD_TWICE,
    BUCKREAD_NO_NAME,
    BUCKREAD_BAD_LABEL,
    BUCKREAD_FULL,
    BUCKREAD_TOO_LARGE
} buckread_code;

typedef struct buckread_answer {
    core_str_t word;
    uint32_t line;
    uint32_t targets;
    uint32_t arguments;
    uint32_t items;
    buckread_code code;
} buckread_answer;

__attribute__((warn_unused_result)) buckread_answer buckread_read(core_str_t text, core_str_t package, const buckread_memory *memory);
__attribute__((warn_unused_result)) const buckread_argument *buckread_find(const buckread_memory *memory, const buckread_target *target, buckread_field field);
__attribute__((warn_unused_result)) bool buckread_label(core_str_t text, core_str_t package, buckread_item *label);
__attribute__((warn_unused_result)) bool buckread_same(const buckread_item *left, const buckread_item *right);

#endif
