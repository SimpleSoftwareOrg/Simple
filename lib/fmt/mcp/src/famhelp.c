#include "lib/fmt/mcp/src/internal.h"

static const char k_action[] = "action";
static const char k_about[] = "about";
static const char k_every_action[] = "One line for each action, with its old tool name in parentheses. help with "
                                     "about=<action> gives its rules and arguments.";
static const char k_one_action[] = "One action, with its old tool name in parentheses.";

static bool takes_only_about(const json_value_t *args) {
    for (size_t index = 0; index < json_len(args); index++) {
        core_str_t key = json_key_at(args, index);
        if (!core_str_eq(key, mcpi_cstr(k_action)) && !core_str_eq(key, mcpi_cstr(k_about))) {
            return false;
        }
    }
    return true;
}

static bool asked_action(const mcp_family_t *family, const json_value_t *about, size_t *asked) {
    core_str_t name = {NULL, 0};
    if (!json_get_str(about, &name)) {
        return false;
    }
    for (size_t index = 0; index < family->n_actions; index++) {
        if (core_str_eq(family->actions[index].name, name)) {
            *asked = index;
            return true;
        }
    }
    return false;
}

static void put_every_action(core_buf_t *text, const mcp_family_t *family) {
    core_buf_put_str(text, mcpi_cstr(k_every_action));
    for (size_t index = 0; index < family->n_actions; index++) {
        mcpi_put_action(text, &family->actions[index], NULL);
    }
}

static bool put_one_action(mcpi_call_t *call, const mcpi_members_t *members, size_t asked) {
    const mcp_action_t *action = &members->family->actions[asked];
    mcpi_found_t found = {0, 0, NULL, NULL};
    if (!mcpi_tool_named(call->srv, action->tool, &found)) {
        return false;
    }
    core_buf_put_str(call->text, mcpi_cstr(k_one_action));
    mcpi_put_action(call->text, action, members->schemas[asked]);
    core_buf_put_char(call->text, '\n');
    core_buf_put_str(call->text, found.row->description);
    return true;
}

static bool put_answer(mcpi_call_t *call, const mcpi_members_t *members, const json_value_t *args) {
    const json_value_t *about = json_obj_get(args, mcpi_cstr(k_about));
    size_t asked = 0;
    if (!takes_only_about(args)) {
        core_buf_put_str(call->text, mcpi_cstr("help takes only about."));
        return false;
    }
    if (about == NULL) {
        put_every_action(call->text, members->family);
        return true;
    }
    if (asked_action(members->family, about, &asked)) {
        return put_one_action(call, members, asked);
    }
    core_buf_put_str(call->text, mcpi_cstr("about: give one of "));
    mcpi_put_action_names(call->text, members->family, false);
    return false;
}

void mcpi_family_help(mcpi_call_t *call, const mcpi_members_t *members, const json_value_t *args) {
    const bool answered = put_answer(call, members, args);
    if (core_buf_overflow(call->text)) {
        call->internal_failure = true;
        return;
    }
    mcpi_write_text_result(call, !answered);
}
