#ifndef MCP_H
#define MCP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"

enum { MCP_TOOL_READ_ONLY = 1, MCP_TOOL_DESTRUCTIVE = 2, MCP_TOOL_IDEMPOTENT = 4 };

typedef bool (*mcp_tool_fn)(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

typedef struct mcp_tool_call {
    mcp_tool_fn run;
} mcp_tool_call;

typedef struct mcp_tool_t {
    core_str_t name, title, description;
    core_str_t input_schema;
    const mcp_tool_call *call;
    uint8_t flags;
} mcp_tool_t;

typedef struct mcp_toolset_t {
    const mcp_tool_t *tools;
    size_t n_tools;
    void *ctx;
} mcp_toolset_t;

typedef struct mcp_action_t {
    core_str_t name;
    core_str_t summary;
    core_str_t tool;
} mcp_action_t;

typedef struct mcp_family_t {
    core_str_t name, title, summary;
    const mcp_action_t *actions;
    size_t n_actions;
} mcp_family_t;

typedef bool (*mcp_admit_fn)(void *ctx, size_t toolset, size_t tool, core_buf_t *text);

typedef struct mcp_admission {
    mcp_admit_fn admits;
} mcp_admission;

typedef struct mcp_server_t {
    core_str_t name, version, instructions;
    const mcp_toolset_t *toolsets;
    size_t n_toolsets;
    const mcp_admission *admit;
    void *admit_ctx;
    const mcp_family_t *families;
    size_t n_families;
} mcp_server_t;

typedef struct mcp_in_t {
    core_str_t protocol_version;
    core_str_t method;
    core_str_t name;
    core_str_t body;
} mcp_in_t;

typedef struct mcp_out_t {
    uint16_t status;
    bool has_body;
} mcp_out_t;

typedef struct mcp_scratch_t {
    core_arena_t *arena;
    core_buf_t *text;
    core_buf_t *body;
} mcp_scratch_t;

__attribute__((warn_unused_result)) bool mcp_handle(const mcp_server_t *srv, const mcp_in_t *in,
                                                    const mcp_scratch_t *scratch, mcp_out_t *out);
#endif
