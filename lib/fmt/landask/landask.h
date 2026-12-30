#ifndef LIB_FMT_LANDASK_LANDASK_H
#define LIB_FMT_LANDASK_LANDASK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/buildask/buildask.h"
#include "lib/fmt/landquestion/landquestion.h"

typedef struct landask_tree {
    core_str_t name;
    buildask_digest tree;
} landask_tree;

typedef struct landask_tools {
    buildask_digest image;
    buildask_digest engine;
} landask_tools;

typedef struct landask_table {
    const landask_tree *trees;
    size_t tree_count;
    const landask_tools *tools;
    size_t tool_count;
} landask_table;

typedef struct landask_case {
    const landquestion *question;
    core_str_t project;
    core_str_t target;
    buildask_digest key;
    uint64_t wall_limit_ms;
    uint64_t memory_limit_bytes;
    uint32_t modes;
    uint32_t store;
} landask_case;

typedef struct landask_found {
    uint64_t target_count;
    buildask_digest targets;
    uint64_t required_checks;
    uint64_t gone_count;
    buildask_digest gone;
    buildask_digest rules;
    buildask_digest judge;
} landask_found;

typedef struct landask_reply {
    const buildask_question *asked;
    const buildask_answer *answer;
    const landask_found *found;
} landask_reply;

typedef struct landask_list_bufs {
    core_buf_t *tree;
    core_buf_t *ahead;
} landask_list_bufs;

typedef struct landask_lists {
    buildask_question tree;
    buildask_question ahead;
} landask_lists;

typedef struct landask_listed {
    landquestion_digest targets;
    landquestion_digest targets_ahead;
} landask_listed;

typedef enum landask_refusal {
    LANDASK_FINE = 0,
    LANDASK_UNKNOWN_TREE,
    LANDASK_UNKNOWN_TREE_AHEAD,
    LANDASK_UNKNOWN_TOOLS,
    LANDASK_NOTHING_REQUIRED,
    LANDASK_OTHER_TARGET,
    LANDASK_NO_LISTS_FOR_ONE,
    LANDASK_NOT_WRITTEN,
    LANDASK_REFUSALS
} landask_refusal;

typedef enum landask_field {
    LANDASK_HOLDS = 0,
    LANDASK_KEY,
    LANDASK_ASKER,
    LANDASK_TARGET_COUNT,
    LANDASK_TARGETS,
    LANDASK_CHECKS,
    LANDASK_GONE_COUNT,
    LANDASK_GONE,
    LANDASK_RULES,
    LANDASK_JUDGE,
    LANDASK_FIELDS
} landask_field;

__attribute__((warn_unused_result)) landask_refusal landask_question(core_buf_t *into, const landask_case *given, const landask_table *table,
                                                                     buildask_question *out);
__attribute__((warn_unused_result)) landask_field landask_answer(const landask_case *given, const landask_reply *reply, buildask_answer *out);
__attribute__((warn_unused_result)) landask_refusal landask_ask_lists(const landask_list_bufs *into, const landask_case *given, const landask_table *table,
                                                                      landask_lists *out);
__attribute__((warn_unused_result)) bool landask_take_lists(const landask_lists *asked, const buildask_answer *tree, const buildask_answer *ahead,
                                                            landask_listed *out);
__attribute__((warn_unused_result)) const char *landask_refusal_text(landask_refusal refusal);
__attribute__((warn_unused_result)) const char *landask_field_text(landask_field field);

#endif
