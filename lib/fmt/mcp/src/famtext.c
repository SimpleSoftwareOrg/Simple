#include "lib/fmt/mcp/src/internal.h"

enum {
    LINE_FRAME_BYTES = 40,
    ARGUMENT_FRAME_BYTES = 13,
    NAME_FRAME_BYTES = 2,
    HELP_NAME_BYTES = 6,
    LISTED_MAX_BYTES = 2048
};

static const char k_how_to_call[] = "Give action and that action's arguments; others are refused. Answers may name an "
                                    "action by its old tool name, shown in parentheses.";
static const char k_how_to_ask[] = "Give action and that action's arguments; others are refused. Before an action you "
                                   "have not used yet, call help (reads only) with about=<action>: its rules and "
                                   "arguments, required ones marked. help alone gives one line for each action. "
                                   "Answers may name an action by its old tool name; help shows it.\nActions: ";
static const char k_asks_for_help[] = "see help";
static const char k_required_mark[] = " (required)";

static const json_value_t *properties_of(const json_value_t *schema) {
    return json_obj_get(schema, mcpi_cstr("properties"));
}

static bool is_required(const json_value_t *schema, core_str_t key) {
    const json_value_t *required = json_obj_get(schema, mcpi_cstr("required"));
    for (size_t index = 0; index < json_len(required); index++) {
        core_str_t name = {NULL, 0};
        if (json_get_str(json_at(required, index), &name) && core_str_eq(name, key)) {
            return true;
        }
    }
    return false;
}

static size_t line_bound(const mcp_action_t *action, const json_value_t *schema) {
    const json_value_t *properties = properties_of(schema);
    size_t bound = action->name.len + action->tool.len + action->summary.len + LINE_FRAME_BYTES;
    for (size_t index = 0; index < json_len(properties); index++) {
        bound += json_key_at(properties, index).len + ARGUMENT_FRAME_BYTES;
    }
    return bound;
}

static void put_arguments(core_buf_t *text, const json_value_t *schema) {
    const json_value_t *properties = properties_of(schema);
    if (json_len(properties) == 0) {
        core_buf_put_str(text, mcpi_cstr(" No arguments."));
        return;
    }
    core_buf_put_str(text, mcpi_cstr(" Arguments: "));
    for (size_t index = 0; index < json_len(properties); index++) {
        core_str_t key = json_key_at(properties, index);
        if (index > 0) {
            core_buf_put_str(text, mcpi_cstr(", "));
        }
        core_buf_put_str(text, key);
        if (is_required(schema, key)) {
            core_buf_put_str(text, mcpi_cstr(k_required_mark));
        }
    }
    core_buf_put_char(text, '.');
}

void mcpi_put_action(core_buf_t *text, const mcp_action_t *action, const json_value_t *schema) {
    core_buf_put_str(text, mcpi_cstr("\n- "));
    core_buf_put_str(text, action->name);
    core_buf_put_str(text, mcpi_cstr(" ("));
    core_buf_put_str(text, action->tool);
    core_buf_put_str(text, mcpi_cstr("): "));
    core_buf_put_str(text, action->summary);
    if (schema != NULL) {
        put_arguments(text, schema);
    }
}

void mcpi_put_action_names(core_buf_t *text, const mcp_family_t *family, bool has_help) {
    for (size_t index = 0; index < family->n_actions; index++) {
        if (index > 0) {
            core_buf_put_str(text, mcpi_cstr(", "));
        }
        core_buf_put_str(text, family->actions[index].name);
    }
    core_buf_put_str(text, mcpi_cstr(has_help ? ", help." : "."));
}

static bool buffer_of(core_arena_t *arena, size_t cap, core_buf_t *buffer) {
    char *storage = core_arena_alloc(arena, cap + 1u, 1);
    return storage != NULL && core_buf_init(buffer, storage, cap + 1u);
}

static bool write_whole(core_arena_t *arena, mcpi_members_t *members) {
    const mcp_family_t *family = members->family;
    size_t cap = family->summary.len + sizeof k_how_to_call;
    core_buf_t buffer;
    for (size_t index = 0; index < family->n_actions; index++) {
        cap += line_bound(&family->actions[index], members->schemas[index]);
    }
    if (!buffer_of(arena, cap, &buffer)) {
        return false;
    }
    core_buf_put_str(&buffer, family->summary);
    core_buf_put_char(&buffer, '\n');
    core_buf_put_str(&buffer, mcpi_cstr(k_how_to_call));
    for (size_t index = 0; index < family->n_actions; index++) {
        mcpi_put_action(&buffer, &family->actions[index], members->schemas[index]);
    }
    members->description = core_buf_str(&buffer);
    return !core_buf_overflow(&buffer);
}

static bool write_names(core_arena_t *arena, mcpi_members_t *members) {
    const mcp_family_t *family = members->family;
    size_t cap = family->summary.len + sizeof k_how_to_ask + HELP_NAME_BYTES;
    core_buf_t buffer;
    for (size_t index = 0; index < family->n_actions; index++) {
        cap += family->actions[index].name.len + NAME_FRAME_BYTES;
    }
    if (!buffer_of(arena, cap, &buffer)) {
        return false;
    }
    core_buf_put_str(&buffer, family->summary);
    core_buf_put_char(&buffer, '\n');
    core_buf_put_str(&buffer, mcpi_cstr(k_how_to_ask));
    mcpi_put_action_names(&buffer, family, true);
    members->description = core_buf_str(&buffer);
    return !core_buf_overflow(&buffer);
}

static bool gets_help(const mcpi_members_t *members) {
    if (members->description.len <= LISTED_MAX_BYTES ||
        core_str_find(members->family->summary, mcpi_cstr(k_asks_for_help)) == CORE_NPOS) {
        return false;
    }
    for (size_t index = 0; index < members->family->n_actions; index++) {
        if (core_str_eq(members->family->actions[index].name, mcpi_cstr("help")) ||
            json_obj_get(properties_of(members->schemas[index]), mcpi_cstr("about")) != NULL) {
            return false;
        }
    }
    return true;
}

bool mcpi_family_describe(core_arena_t *arena, mcpi_members_t *members) {
    if (!write_whole(arena, members)) {
        return false;
    }
    members->has_help = gets_help(members);
    return !members->has_help || write_names(arena, members);
}
