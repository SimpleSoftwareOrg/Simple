#include <string.h>

#include "tools/deskcrop/src/deskcrop_internal.h"

typedef struct deskcrop_raw_args {
    const char *png_text;
    const char *rect_text;
    const char *screen_text;
    const char *tol_text;
    const char *out_text;
    const char *control_text;
    const char *delta_text;
} deskcrop_raw_args;

typedef struct deskcrop_arg_cursor {
    int32_t count;
    int32_t index;
    char **arguments;
    deskcrop_error *error;
} deskcrop_arg_cursor;

typedef struct deskcrop_option_row {
    const char *name;
    const char **target;
} deskcrop_option_row;

static bool deskcrop_take_named(deskcrop_arg_cursor *cursor, const char *name, const char **target,
                                bool *matched) {
    const char *argument = cursor->arguments[cursor->index];
    *matched = strcmp(argument, name) == 0;
    if (!*matched) {
        return true;
    }
    if (cursor->index + 1 >= cursor->count) {
        return deskcrop_fail_with(cursor->error, "missing value for ", name);
    }
    if (*target != NULL) {
        return deskcrop_fail_with(cursor->error, "option given twice: ", name);
    }
    *target = cursor->arguments[cursor->index + 1];
    if ((*target)[0] == '\0') {
        return deskcrop_fail_with(cursor->error, "empty value for ", name);
    }
    cursor->index += 2;
    return true;
}

static bool deskcrop_take_rows(deskcrop_arg_cursor *cursor, const deskcrop_option_row *rows,
                               size_t count, bool *matched) {
    for (size_t slot = 0u; slot < count; slot++) {
        if (!deskcrop_take_named(cursor, rows[slot].name, rows[slot].target, matched)) {
            return false;
        }
        if (*matched) {
            return true;
        }
    }
    return true;
}

static bool deskcrop_parse_one_option(deskcrop_arg_cursor *cursor, deskcrop_raw_args *raw,
                                      bool *matched) {
    const deskcrop_option_row rows[7] = {
        {"--png", &raw->png_text},
        {"--rect", &raw->rect_text},
        {"--screen", &raw->screen_text},
        {"--tol", &raw->tol_text},
        {"--out", &raw->out_text},
        {"--control", &raw->control_text},
        {"--delta", &raw->delta_text}
    };
    return deskcrop_take_rows(cursor, rows, 7u, matched);
}

static bool deskcrop_scan_options(deskcrop_arg_cursor *cursor, deskcrop_raw_args *raw) {
    while (cursor->index < cursor->count) {
        bool matched = false;
        if (!deskcrop_parse_one_option(cursor, raw, &matched)) {
            return false;
        }
        if (!matched) {
            return deskcrop_fail_with(cursor->error, "unknown option: ",
                                      cursor->arguments[cursor->index]);
        }
    }
    return true;
}

static bool deskcrop_parse_tol_text(const char *text, uint32_t *out_tol, deskcrop_error *error) {
    uint32_t tolerance = 0u;
    if (text == NULL) {
        *out_tol = 0u;
        return true;
    }
    if (!deskcrop_tolerance_parse(core_str_from_cstr(text), &tolerance)) {
        return deskcrop_fail(error, "invalid --tol value");
    }
    *out_tol = tolerance;
    return true;
}

static bool deskcrop_parse_delta_text(const char *text, uint32_t *out_delta,
                                      deskcrop_error *error) {
    uint32_t delta = 0u;
    if (text == NULL) {
        *out_delta = 0u;
        return true;
    }
    if (!deskcrop_delta_parse(core_str_from_cstr(text), &delta)) {
        return deskcrop_fail(error, "invalid --delta value");
    }
    *out_delta = delta;
    return true;
}

static bool deskcrop_check_delta_use(const deskcrop_raw_args *raw, deskcrop_error *error) {
    if (raw->delta_text == NULL) return true;
    if (raw->out_text == NULL && raw->control_text == NULL) {
        return deskcrop_fail(error, "--delta requires --out or --control");
    }
    return true;
}

static bool deskcrop_validate_names(const deskcrop_raw_args *raw, deskcrop_error *error) {
    if (raw->screen_text != NULL &&
        !deskcrop_name_valid(core_str_from_cstr(raw->screen_text))) {
        return deskcrop_fail(error, "invalid --screen name");
    }
    if (raw->control_text != NULL &&
        !deskcrop_name_valid(core_str_from_cstr(raw->control_text))) {
        return deskcrop_fail(error, "invalid --control name");
    }
    return true;
}

static bool deskcrop_check_required(const deskcrop_raw_args *raw, deskcrop_error *error) {
    if (raw->png_text == NULL) {
        return deskcrop_fail(error, "missing --png");
    }
    if (raw->rect_text == NULL) {
        return deskcrop_fail(error, "missing --rect");
    }
    if (raw->screen_text == NULL && raw->control_text == NULL) {
        return deskcrop_fail(error, "missing --screen or --control");
    }
    return true;
}

static void deskcrop_store_options(const deskcrop_raw_args *raw, uint32_t tolerance,
                                   uint32_t delta, deskcrop_options *options) {
    options->png_path = raw->png_text;
    options->out_dir = raw->out_text;
    options->screen_name = raw->screen_text;
    options->control_name = raw->control_text;
    options->tol = tolerance;
    options->delta = delta;
    options->has_screen = raw->screen_text != NULL;
    options->has_control = raw->control_text != NULL;
    options->has_out = raw->out_text != NULL;
}

static bool deskcrop_finish_options(const deskcrop_raw_args *raw, deskcrop_options *options,
                                    deskcrop_error *error) {
    uint32_t tolerance = 0u;
    uint32_t delta = 0u;
    if (!deskcrop_check_required(raw, error)) return false;
    if (!deskcrop_parse_tol_text(raw->tol_text, &tolerance, error)) return false;
    if (!deskcrop_parse_delta_text(raw->delta_text, &delta, error)) return false;
    if (!deskcrop_check_delta_use(raw, error)) return false;
    if (!deskcrop_validate_names(raw, error)) return false;
    if (!deskcrop_rect_parse(core_str_from_cstr(raw->rect_text), &options->rect)) {
        return deskcrop_fail(error, "invalid --rect value");
    }
    deskcrop_store_options(raw, tolerance, delta, options);
    return true;
}

bool deskcrop_parse_args(int32_t count, char **arguments, deskcrop_options *options,
                         deskcrop_error *error) {
    deskcrop_raw_args raw = {NULL, NULL, NULL, NULL, NULL, NULL, NULL};
    deskcrop_arg_cursor cursor = {count, 1, arguments, error};
    if (options == NULL || error == NULL) {
        return false;
    }
    memset(options, 0, sizeof *options);
    memset(error, 0, sizeof *error);
    if (count < 1 || arguments == NULL) {
        return deskcrop_fail(error, "missing arguments");
    }
    if (!deskcrop_scan_options(&cursor, &raw)) {
        return false;
    }
    return deskcrop_finish_options(&raw, options, error);
}
