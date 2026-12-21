#include <string.h>

#include "tools/deskimage/src/deskimage_internal.h"

typedef struct deskimage_arg_state {
    deskimage_work *work;
    int count;
    int index;
    char **arguments;
    bool end_options;
} deskimage_arg_state;

typedef enum deskimage_arg_result {
    DESKIMAGE_ARG_OK = 0,
    DESKIMAGE_ARG_HELP,
    DESKIMAGE_ARG_ERROR
} deskimage_arg_result;

static bool deskimage_fail_expected_value(deskimage_arg_state *state, const char *option) {
    core_buf_t buf;
    deskimage_error_start_bare(&state->work->error, &buf);
    core_buf_put_str(&buf, core_str_from_cstr("argument "));
    core_buf_put_str(&buf, core_str_from_cstr(option));
    core_buf_put_str(&buf, core_str_from_cstr(": expected one argument"));
    return false;
}

typedef struct deskimage_arg_option {
    const char *name;
    const char **target;
} deskimage_arg_option;

static bool deskimage_named_option_equals(const char *argument, const char *name, const char **value) {
    size_t length = strlen(name);
    if (strncmp(argument, name, length) != 0 || argument[length] != '=') {
        return false;
    }
    *value = argument + length + 1u;
    return true;
}

static bool deskimage_parse_named_option(deskimage_arg_state *state, const char *name,
                                         const char **target, bool *matched) {
    const char *argument = state->arguments[state->index];
    const char *value = NULL;
    if (strcmp(argument, name) != 0) {
        *matched = deskimage_named_option_equals(argument, name, &value);
        if (!*matched) {
            return false;
        }
        *target = value;
        state->index++;
        return true;
    }
    *matched = true;
    if (state->index + 1 >= state->count) {
        return deskimage_fail_expected_value(state, name);
    }
    *target = state->arguments[state->index + 1];
    state->index += 2;
    return true;
}

static bool deskimage_fail_unrecognized(deskimage_arg_state *state, const char *argument) {
    core_buf_t buf;
    deskimage_error_start_bare(&state->work->error, &buf);
    core_buf_put_str(&buf, core_str_from_cstr("unrecognized arguments: "));
    core_buf_put_str(&buf, core_str_from_cstr(argument));
    return false;
}

static bool deskimage_parse_option(deskimage_arg_state *state) {
    const char *argument = state->arguments[state->index];
    deskimage_options *options = &state->work->options;
    deskimage_arg_option rows[3] = {
        {"--interface", &options->interface_name},
        {"--resolver", &options->resolver_text},
        {"--upstream", &options->upstream_text},
    };
    for (uint32_t index = 0; index < 3u; index++) {
        bool matched = false;
        if (deskimage_parse_named_option(state, rows[index].name, rows[index].target, &matched)) {
            return true;
        }
        if (matched) {
            return false;
        }
    }
    return deskimage_fail_unrecognized(state, argument);
}

static bool deskimage_parse_positional(deskimage_arg_state *state) {
    deskimage_options *options = &state->work->options;
    if (options->playbook_count >= DESKIMAGE_MAX_PLAYBOOK_FILES) {
        return deskimage_error_bare_text(&state->work->error, "too many playbook files (max 128)");
    }
    options->playbook_paths[options->playbook_count] = state->arguments[state->index];
    options->playbook_count++;
    state->index++;
    return true;
}

static bool deskimage_is_help_option(const char *argument) {
    return strcmp(argument, "-h") == 0 || strcmp(argument, "--help") == 0;
}

static bool deskimage_consume_marker(deskimage_arg_state *state, const char *argument) {
    if (state->end_options || strcmp(argument, "--") != 0) {
        return false;
    }
    state->end_options = true;
    state->index++;
    return true;
}

static bool deskimage_start_dash_option(const deskimage_arg_state *state, const char *argument) {
    return !state->end_options && argument[0] == '-' && argument[1] != '\0';
}

static deskimage_arg_result deskimage_parse_next(deskimage_arg_state *state) {
    const char *argument = state->arguments[state->index];
    if (deskimage_consume_marker(state, argument)) {
        return DESKIMAGE_ARG_OK;
    }
    if (!state->end_options && deskimage_is_help_option(argument)) {
        return DESKIMAGE_ARG_HELP;
    }
    if (deskimage_start_dash_option(state, argument)) {
        if (!deskimage_parse_option(state)) {
            return DESKIMAGE_ARG_ERROR;
        }
        return DESKIMAGE_ARG_OK;
    }
    if (!deskimage_parse_positional(state)) {
        return DESKIMAGE_ARG_ERROR;
    }
    return DESKIMAGE_ARG_OK;
}

static deskimage_arg_result deskimage_parse_arguments(deskimage_arg_state *state) {
    while (state->index < state->count) {
        deskimage_arg_result result = deskimage_parse_next(state);
        if (result != DESKIMAGE_ARG_OK) {
            return result;
        }
    }
    return DESKIMAGE_ARG_OK;
}

bool deskimage_parse_cli(deskimage_work *work, int count, char **arguments, bool *wants_help) {
    deskimage_arg_state state = {work, count, 1, arguments, false};
    *wants_help = false;
    if (work == NULL || arguments == NULL) {
        return false;
    }
    deskimage_arg_result result = deskimage_parse_arguments(&state);
    if (result == DESKIMAGE_ARG_ERROR) {
        return false;
    }
    if (result == DESKIMAGE_ARG_HELP) {
        *wants_help = true;
        return true;
    }
    if (work->options.resolver_text == NULL) {
        return deskimage_error_bare_text(&work->error, "the following arguments are required: --resolver");
    }
    return true;
}
