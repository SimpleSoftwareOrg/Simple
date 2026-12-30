#ifndef TOOLS_GRAPHASK_GRAPHASK_H
#define TOOLS_GRAPHASK_GRAPHASK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/buildgraph/buildgraph.h"

enum {
    GRAPHASK_MAX_FILES = BUILDGRAPH_FILES,
    GRAPHASK_MAX_DIRS = 8192,
    GRAPHASK_MAX_DEPTH = 32,
    GRAPHASK_MAX_PATH = BUILDGRAPH_PATH_MOST,
    GRAPHASK_MAX_FULL_PATH = 1024,
    GRAPHASK_MAX_FILE_BYTES = BUCKREAD_BYTES,
    GRAPHASK_MAX_OUT_LINE = 2048,
    GRAPHASK_MAX_ERROR_BYTES = 512,
    GRAPHASK_MAX_TARGETS = BUILDGRAPH_TARGETS,
    GRAPHASK_MAX_USES = BUILDGRAPH_USES
};

typedef enum graphask_exit {
    GRAPHASK_OK = 0,
    GRAPHASK_EXIT_USAGE = 1,
    GRAPHASK_EXIT_IO = 2,
    GRAPHASK_EXIT_MISSING = 3,
    GRAPHASK_EXIT_GRAPH = 4,
    GRAPHASK_EXIT_OUTPUT = 6
} graphask_exit;

typedef enum graphask_mode {
    GRAPHASK_MODE_ALL = 0,
    GRAPHASK_MODE_RELEASE = 1,
    GRAPHASK_MODE_SANITIZER = 2,
    GRAPHASK_MODE_FUZZ = 4
} graphask_mode;

typedef struct graphask_limits {
    uint32_t max_files;
    uint32_t max_dirs;
    uint32_t max_depth;
    uint32_t max_path_bytes;
    size_t max_file_bytes;
} graphask_limits;

typedef struct graphask_writer {
    void *context;
    bool (*write)(void *context, const char *bytes, size_t length);
} graphask_writer;

typedef struct graphask_edge {
    uint32_t from;
    uint32_t use_index;
} graphask_edge;

typedef struct graphask_state {
    buildgraph graph;
    buildgraph_work work;
    buildgraph_entry entries[GRAPHASK_MAX_FILES];
    char paths[GRAPHASK_MAX_FILES][GRAPHASK_MAX_PATH + 1];
    uint32_t entry_count;
    char dirs[GRAPHASK_MAX_DIRS][GRAPHASK_MAX_PATH + 1];
    uint32_t dir_depths[GRAPHASK_MAX_DIRS];
    uint32_t dir_head;
    uint32_t dir_tail;
    char file_buf[GRAPHASK_MAX_FILE_BYTES];
    char full_path[GRAPHASK_MAX_FULL_PATH + 1];
    char root_path[GRAPHASK_MAX_FULL_PATH + 1];
    size_t root_len;
    char error_buf[GRAPHASK_MAX_ERROR_BYTES];
    char line_buf[GRAPHASK_MAX_OUT_LINE];
    char left_buf[GRAPHASK_MAX_OUT_LINE];
    char right_buf[GRAPHASK_MAX_OUT_LINE];
    char prev_buf[GRAPHASK_MAX_OUT_LINE];
    uint32_t order[GRAPHASK_MAX_TARGETS];
    graphask_edge edges[GRAPHASK_MAX_USES];
    buildgraph_set set;
    graphask_limits limits;
    uint32_t file_read_count;
} graphask_state;

graphask_limits graphask_default_limits(void);
int graphask_load_dir(graphask_state *state, const char *root, const graphask_limits *limits);
int graphask_build_entries(graphask_state *state, const buildgraph_source *source);
int graphask_run_args(graphask_state *state, int count, const char *const *words, const graphask_writer *out);
int graphask_command(graphask_state *state, int count, const char *const *words, const graphask_writer *out);
const char *graphask_error(const graphask_state *state);
const char *graphask_kind_name(uint32_t kind);
bool graphask_format_target(const buildgraph *graph, uint32_t target_index, core_buf_t *buffer);
bool graphask_format_use(const buildgraph *graph, uint32_t use_index, core_buf_t *buffer);

#endif
