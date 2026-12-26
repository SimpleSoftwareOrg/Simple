#ifndef TOOLS_GRAPHASK_TESTS_GRAPHASK_KIT_H
#define TOOLS_GRAPHASK_TESTS_GRAPHASK_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/graphask/graphask.h"

enum { GRAPHASK_KIT_FILES = 64, GRAPHASK_KIT_OUT = 16384, GRAPHASK_KIT_PATH = 512 };

typedef struct graphask_kit_file {
    const char *path;
    const char *text;
} graphask_kit_file;

typedef struct graphask_kit_tree {
    graphask_kit_file files[GRAPHASK_KIT_FILES];
    buildgraph_entry entries[GRAPHASK_KIT_FILES];
    uint32_t count;
} graphask_kit_tree;

typedef struct graphask_kit_sink {
    char bytes[GRAPHASK_KIT_OUT];
    core_buf_t buffer;
} graphask_kit_sink;

void graphask_kit_clear(graphask_kit_tree *tree);
void graphask_kit_put(graphask_kit_tree *tree, const char *path, const char *text);
void graphask_kit_base(graphask_kit_tree *tree);
int graphask_kit_build(graphask_state *state, graphask_kit_tree *tree);
void graphask_kit_sink_reset(graphask_kit_sink *sink, graphask_writer *out);
core_str_t graphask_kit_output(const graphask_kit_sink *sink);
bool graphask_kit_eq(const graphask_kit_sink *sink, const char *expected);
bool graphask_kit_make_temp(char *out, size_t room);
bool graphask_kit_write_file(const char *root, const char *rel_path, const char *text);
bool graphask_kit_write_bytes(const char *root, const char *rel_path, const char *bytes, size_t length);
bool graphask_kit_make_dir(const char *root, const char *rel_path);
bool graphask_kit_make_fifo(const char *root, const char *rel_path);
bool graphask_kit_make_symlink(const char *root, const char *target, const char *rel_path);
void graphask_kit_remove_path(const char *root, const char *rel_path);
bool graphask_kit_same_hex64(core_str_t text, bool all_zero);

#endif
