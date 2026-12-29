#ifndef LIB_DS_RULESTEPS_TESTS_RULESTEPS_KIT_H
#define LIB_DS_RULESTEPS_TESTS_RULESTEPS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/rulesteps/rulesteps.h"

enum {
    RULESTEPS_KIT_FILES = 64,
    RULESTEPS_KIT_STORAGE = 32768
};

typedef struct rulesteps_kit_file {
    core_str_t path;
    core_str_t text;
} rulesteps_kit_file;

typedef struct rulesteps_kit_tree {
    rulesteps_kit_file files[RULESTEPS_KIT_FILES];
    buildgraph_entry entries[RULESTEPS_KIT_FILES];
    uint32_t count;
    size_t used;
    char storage[RULESTEPS_KIT_STORAGE];
} rulesteps_kit_tree;

void rulesteps_kit_clear(rulesteps_kit_tree *tree);
void rulesteps_kit_set(rulesteps_kit_tree *tree, const char *path, const char *text);
__attribute__((warn_unused_result)) bool rulesteps_kit_write(rulesteps_kit_tree *tree, const char *path, core_str_t text);
void rulesteps_kit_base(rulesteps_kit_tree *tree);
__attribute__((warn_unused_result)) buildgraph_answer rulesteps_kit_make(buildgraph *graph, rulesteps_kit_tree *tree, buildgraph_work *work);
void rulesteps_kit_close(const buildgraph *graph, buildgraph_mode mode, buildgraph_set *set);
__attribute__((warn_unused_result)) rulesteps_code rulesteps_kit_steps(rulesteps *steps, const buildgraph *graph, const buildgraph_set *set,
                                                                       buildgraph_mode mode);
__attribute__((warn_unused_result)) core_str_t rulesteps_kit_label(const buildgraph *graph, uint32_t node, core_buf_t *buffer);
__attribute__((warn_unused_result)) bool rulesteps_kit_print(const rulesteps *steps, rulesteps_work *work, rulesteps_words *words, core_buf_t *out);
void rulesteps_kit_sha256(core_str_t text, char hex[65]);
__attribute__((warn_unused_result)) uint32_t rulesteps_kit_find_arg(const rulesteps_words *words, const char *wanted);
__attribute__((warn_unused_result)) bool rulesteps_kit_has_str(const core_str_t *list, uint32_t count, const char *wanted);
__attribute__((warn_unused_result)) bool rulesteps_kit_same_label(const buildgraph *graph, uint32_t node, const char *wanted);
__attribute__((warn_unused_result)) uint32_t rulesteps_kit_step_of(const rulesteps *steps, uint32_t kind, const char *label);

#endif
