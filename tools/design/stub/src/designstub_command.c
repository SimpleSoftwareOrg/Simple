#include <string.h>

#include "tools/design/stub/src/designstub_internal.h"

static const char usage_text[] = "usage: designstub [--figures NAME,NAME] FOLDER OUT\n";

static bool parse_figures(const char *raw, core_str_t *figures, uint32_t *count) {
    core_str_t rest = core_str_from_cstr(raw);
    core_str_t item = {NULL, 0u};
    while (rest.len > 0u) {
        if (*count >= DESIGNCHECK_FIGURES) return false;
        (void)core_str_split_once(rest, core_str_from_cstr(","), &item, &rest);
        if (item.len == 0u) return false;
        figures[(*count)++] = item;
    }
    return true;
}

static bool parse_args(const designstub_call *call, designstub_cli_args *args) {
    for (int index = 1; index < call->count; index++) {
        const char *word = call->words[index];
        if (strcmp(word, "--figures") == 0 && index + 1 < call->count) {
            index++;
            if (!parse_figures(call->words[index], args->figures, &args->fig_count)) return false;
        } else if (strncmp(word, "--", 2u) == 0) {
            return false;
        } else if (args->folder == NULL) {
            args->folder = word;
        } else if (args->out_dir == NULL) {
            args->out_dir = word;
        } else {
            return false;
        }
    }
    return args->folder != NULL && args->out_dir != NULL;
}

static int reply_error(designstub_call *call, core_buf_t *into, const designstub_error *error, int code) {
    (void)designstub_format_error(error, into);
    call->text = core_buf_str(into);
    call->to_errors = true;
    return code;
}

static int reply_summary(designstub_call *call, core_buf_t *into, const designstub_state *state) {
    designstub_put_str(into, "files: ");
    core_buf_put_u64(into, state->file_count);
    designstub_put_str(into, "\nsubsystems: ");
    core_buf_put_u64(into, state->subsys_count);
    designstub_put_str(into, "\nmodules: ");
    core_buf_put_u64(into, state->module_count);
    core_buf_put_char(into, '\n');
    call->text = core_buf_str(into);
    call->to_errors = false;
    return 0;
}

int designstub_command(designstub_call *call, designstub_state *state) {
    if (call == NULL || state == NULL) return 2;
    core_buf_t into;
    if (!core_buf_init(&into, call->out, call->out_bytes)) return 2;
    designstub_reset(state);
    designstub_cli_args args = {.figures = state->scratch_figures};
    if (!parse_args(call, &args)) {
        call->text = core_str_from_cstr(usage_text);
        call->to_errors = true;
        return 2;
    }
    designcheck_options options = {.figures = args.figures, .figure_count = args.fig_count};
    int code = designstub_build_folder_again(args.folder, args.fig_count > 0u ? &options : NULL, state);
    if (code != 0) return reply_error(call, &into, &state->error, code);
    if (designstub_write_dir(args.out_dir, state, &state->error) != 0) return reply_error(call, &into, &state->error, 2);
    return reply_summary(call, &into, state);
}
