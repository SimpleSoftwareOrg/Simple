#include "lib/base/core/buf.h"
#include "tools/deskcrop/src/deskcrop_internal.h"

static void deskcrop_format_rect(core_buf_t *buffer, const deskcrop_rect *rect) {
    core_buf_put_u64(buffer, (uint64_t)rect->left);
    core_buf_put_char(buffer, ',');
    core_buf_put_u64(buffer, (uint64_t)rect->top);
    core_buf_put_char(buffer, ',');
    core_buf_put_u64(buffer, (uint64_t)rect->width);
    core_buf_put_char(buffer, ',');
    core_buf_put_u64(buffer, (uint64_t)rect->height);
}

static bool deskcrop_build_check(core_buf_t *buffer, const deskcrop_work *work,
                                 const deskcrop_options *options) {
    core_buf_put_str(buffer, core_str_from_cstr("check "));
    core_buf_put_str(buffer, core_str_from_cstr(options->screen_name));
    core_buf_put_str(buffer, core_str_from_cstr(options->has_out ? " crop " : " hash "));
    deskcrop_format_rect(buffer, &options->rect);
    core_buf_put_char(buffer, ' ');
    core_buf_put_str(buffer, core_str_from_cstr(options->has_out ? work->blob_name :
                                                                    work->hash_hex));
    if (options->has_out) {
        core_buf_put_char(buffer, ' ');
        core_buf_put_u64(buffer, (uint64_t)options->tol);
        if (options->delta != 0u) {
            core_buf_put_char(buffer, ' ');
            core_buf_put_u64(buffer, (uint64_t)options->delta);
        }
    }
    return !core_buf_overflow(buffer);
}

static bool deskcrop_build_control(core_buf_t *buffer, const deskcrop_work *work,
                                   const deskcrop_options *options) {
    core_buf_put_str(buffer, core_str_from_cstr(work->blob_name));
    core_buf_put_char(buffer, ':');
    core_buf_put_u64(buffer, (uint64_t)options->tol);
    if (options->delta != 0u) {
        core_buf_put_char(buffer, ':');
        core_buf_put_u64(buffer, (uint64_t)options->delta);
    }
    return !core_buf_overflow(buffer);
}

static bool deskcrop_build_output(deskcrop_work *work, const deskcrop_options *options,
                                  deskcrop_error *error) {
    core_buf_t buffer;
    bool built;
    if (!core_buf_init(&buffer, work->output, sizeof work->output)) {
        return deskcrop_fail(error, "cannot format output");
    }
    if (options->has_control) {
        built = deskcrop_build_control(&buffer, work, options);
    } else {
        built = deskcrop_build_check(&buffer, work, options);
    }
    if (!built) {
        return deskcrop_fail(error, "cannot format output");
    }
    return true;
}

static bool deskcrop_execute(deskcrop_work *work, const deskcrop_options *options,
                             deskcrop_error *error) {
    if (!deskcrop_read_png(work, options->png_path, error)) {
        return false;
    }
    if (!deskcrop_process_png(work, options, error)) {
        return false;
    }
    if (options->has_out && !deskcrop_store_blob(work, options->out_dir, error)) {
        return false;
    }
    return deskcrop_build_output(work, options, error);
}

static bool deskcrop_context_valid(const deskcrop_context *context) {
    if (context == NULL || context->work == NULL) {
        return false;
    }
    if (context->out_sink.write_line == NULL || context->err_sink.write_line == NULL) {
        return false;
    }
    return true;
}

static int32_t deskcrop_failure(deskcrop_context *context, const deskcrop_error *error,
                                const char *fallback) {
    const char *message = error->set ? error->text : fallback;
    (void)context->err_sink.write_line(context->err_sink.context, core_str_from_cstr(message));
    return DESKCROP_EXIT_ERROR;
}

int32_t deskcrop_cli_main(int32_t count, char **arguments, deskcrop_context *context) {
    deskcrop_options options;
    deskcrop_error error;
    if (!deskcrop_context_valid(context)) {
        return DESKCROP_EXIT_ERROR;
    }
    if (!deskcrop_parse_args(count, arguments, &options, &error)) {
        return deskcrop_failure(context, &error, "invalid arguments");
    }
    if (!deskcrop_execute(context->work, &options, &error)) {
        return deskcrop_failure(context, &error, "command failed");
    }
    if (!context->out_sink.write_line(context->out_sink.context,
                                      core_str_from_cstr(context->work->output))) {
        return deskcrop_failure(context, &error, "cannot write output");
    }
    return DESKCROP_EXIT_OK;
}
