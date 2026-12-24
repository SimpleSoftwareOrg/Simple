#include "lib/fmt/mcp/src/internal.h"

enum { ESCAPE_GROWTH = 3, OBJECT_BRACES = 2 };

typedef struct family_action_t {
    const mcp_family_t *family;
    const mcp_action_t *action;
} family_action_t;

static const char k_action_key[] = "action";

static core_str_t action_key(void) { return (core_str_t){k_action_key, sizeof k_action_key - 1u}; }

static const mcp_family_t *family_named(const mcp_server_t *srv, core_str_t name) {
    for (size_t index = 0; index < srv->n_families; index++) {
        if (core_str_eq(srv->families[index].name, name)) {
            return &srv->families[index];
        }
    }
    return NULL;
}

static bool action_running(const mcp_server_t *srv, core_str_t tool, family_action_t *found) {
    for (size_t index = 0; index < srv->n_families; index++) {
        const mcp_family_t *family = &srv->families[index];
        for (size_t action = 0; action < family->n_actions; action++) {
            if (core_str_eq(family->actions[action].tool, tool)) {
                *found = (family_action_t){family, &family->actions[action]};
                return true;
            }
        }
    }
    return false;
}

static const mcp_action_t *action_named(const mcp_family_t *family, const json_value_t *value) {
    core_str_t name = {NULL, 0};
    if (!json_get_str(value, &name)) {
        return NULL;
    }
    for (size_t index = 0; index < family->n_actions; index++) {
        if (core_str_eq(family->actions[index].name, name)) {
            return &family->actions[index];
        }
    }
    return NULL;
}

static void answer_text(mcpi_call_t *call) {
    if (core_buf_overflow(call->text)) {
        call->internal_failure = true;
        return;
    }
    mcpi_write_text_result(call, true);
}

static void refuse_old_name(mcpi_call_t *call, core_str_t tool, const family_action_t *found) {
    core_buf_put_str(call->text, mcpi_cstr("Unknown tool "));
    core_buf_put_str(call->text, tool);
    core_buf_put_str(call->text, mcpi_cstr(": it is now the tool "));
    core_buf_put_str(call->text, found->family->name);
    core_buf_put_str(call->text, mcpi_cstr(" with action "));
    core_buf_put_str(call->text, found->action->name);
    core_buf_put_char(call->text, '.');
    answer_text(call);
}

static void answer_without_tool(mcpi_call_t *call, const mcp_family_t *family, const json_value_t *args) {
    const json_value_t *value = json_obj_get(args, action_key());
    mcpi_members_t members = {family, NULL, 0, {NULL, 0}, false};
    core_str_t name = {NULL, 0};
    const bool asked = json_get_str(value, &name) && core_str_eq(name, mcpi_cstr("help"));
    const bool parsed = mcpi_family_members(call, family, &members);
    const bool has_help = parsed && members.has_help;
    if (asked && !parsed) {
        call->internal_failure = true;
        return;
    }
    if (asked && has_help) {
        mcpi_family_help(call, &members, args);
        return;
    }
    core_buf_put_str(call->text, mcpi_cstr(value == NULL ? "action: required; give one of " : "action: give one of "));
    mcpi_put_action_names(call->text, family, has_help);
    answer_text(call);
}

static bool write_without_action(json_writer_t *writer, mcpi_frame_t *frames, const json_value_t *args) {
    json_w_begin_object(writer);
    for (size_t index = 0; index < json_len(args); index++) {
        core_str_t key = json_key_at(args, index);
        if (core_str_eq(key, action_key())) {
            continue;
        }
        json_w_key(writer, key);
        if (!mcpi_emit_value(writer, frames, json_at(args, index))) {
            return false;
        }
    }
    json_w_end_object(writer);
    return json_w_done(writer);
}

static bool strip_action(mcpi_call_t *call, const json_value_t *args, const json_value_t **stripped) {
    size_t cap = ESCAPE_GROWTH * call->in->body.len + OBJECT_BRACES;
    char *storage = core_arena_alloc(call->scratch, cap + 1u, 1);
    mcpi_frame_t *frames = mcpi_frames(call->scratch);
    core_buf_t buffer;
    json_writer_t writer;
    if (storage == NULL || frames == NULL || !core_buf_init(&buffer, storage, cap + 1u)) {
        return false;
    }
    if (!json_w_init(&writer, &buffer) || !write_without_action(&writer, frames, args)) {
        return false;
    }
    return json_parse(call->scratch, core_buf_str(&buffer), NULL, stripped, NULL) == JSON_OK;
}

static void run_action(mcpi_call_t *call, const mcp_family_t *family, const json_value_t *args) {
    const mcp_action_t *action = action_named(family, json_obj_get(args, action_key()));
    const json_value_t *stripped = NULL;
    mcpi_found_t found = {0, 0, NULL, NULL};
    if (action == NULL) {
        answer_without_tool(call, family, args);
        return;
    }
    if (!mcpi_tool_named(call->srv, action->tool, &found) || !strip_action(call, args, &stripped)) {
        call->internal_failure = true;
        return;
    }
    mcpi_admit_and_run(call, &found, stripped);
}

void mcpi_family_call(mcpi_call_t *call, core_str_t name, const json_value_t *args) {
    const mcp_family_t *family = family_named(call->srv, name);
    family_action_t old = {NULL, NULL};
    if (family == NULL && action_running(call->srv, name, &old)) {
        refuse_old_name(call, name, &old);
        return;
    }
    if (family == NULL) {
        mcpi_rpc_error(call, MCPI_INVALID_PARAMS, "Unknown tool");
        return;
    }
    if (args != NULL && json_type(args) != JSON_OBJECT) {
        mcpi_rpc_error(call, MCPI_INVALID_PARAMS, "Invalid params: arguments must be an object");
        return;
    }
    run_action(call, family, args);
}
