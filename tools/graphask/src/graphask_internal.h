#ifndef TOOLS_GRAPHASK_SRC_GRAPHASK_INTERNAL_H
#define TOOLS_GRAPHASK_SRC_GRAPHASK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/graphask/graphask.h"

int graphask_fail(graphask_state *state, int code, const char *reason, core_str_t subject);
int graphask_compare_bytes(core_str_t left, core_str_t right);
bool graphask_write_buf(const graphask_writer *out, const core_buf_t *buffer);
bool graphask_write_line(graphask_state *state, const graphask_writer *out, core_str_t text);
bool graphask_parse_package(core_str_t raw, core_str_t *out);
bool graphask_parse_target(core_str_t raw, core_str_t *package_out, core_str_t *name_out);
bool graphask_parse_file(core_str_t raw, core_str_t *out);
bool graphask_format_edge(const buildgraph *graph, graphask_edge edge, core_buf_t *buffer);
bool graphask_format_hex(const uint8_t *bytes, size_t count, core_buf_t *buffer);

void graphask_sort_entries(buildgraph_entry *entries, uint32_t count);
void graphask_sort_targets(graphask_state *state, uint32_t count);
void graphask_sort_uses(graphask_state *state, uint32_t count);
void graphask_sort_edges(graphask_state *state, uint32_t count);

int graphask_ask_touched(graphask_state *state, int count, const char *const *words, const graphask_writer *out);
int graphask_ask_parents(graphask_state *state, core_str_t raw_package, const graphask_writer *out);
int graphask_ask_users(graphask_state *state, core_str_t raw_package, const graphask_writer *out);
int graphask_ask_tests(graphask_state *state, int count, const char *const *words, const graphask_writer *out);
int graphask_ask_required(graphask_state *state, graphask_mode mode, const graphask_writer *out);
int graphask_ask_digest(graphask_state *state, core_str_t raw_target, const graphask_writer *out);
int graphask_ask_targets(graphask_state *state, const graphask_writer *out);
int graphask_ask_deps(graphask_state *state, int count, const char *const *words, const graphask_writer *out);

#endif
