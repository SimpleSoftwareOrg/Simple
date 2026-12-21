#include <string.h>

#include "tools/deskimage/src/deskimage_internal.h"

static const char deskimage_help_text[] =
    "usage: deskimage [-h] [--interface INTERFACE] --resolver RESOLVER\n"
    "                 [--upstream UPSTREAM]\n"
    "                 [playbooks ...]\n"
    "\n"
    "positional arguments:\n"
    "  playbooks             playbook files to read\n"
    "\n"
    "options:\n"
    "  -h, --help            show this help message and exit\n"
    "  --interface INTERFACE\n"
    "                        guest tap interface name (default: deskguest0)\n"
    "  --resolver RESOLVER   local resolver address reachable by the guest on port 53\n"
    "  --upstream UPSTREAM   upstream DNS server address for allowed names\n"
    "                        (default: 192.0.2.53)\n";

void deskimage_work_reset(deskimage_work *work) {
    if (work == NULL) {
        return;
    }
    work->hosts.count = 0;
    deskimage_error_clear(&work->error);
    (void)core_buf_init(&work->output, work->output_storage, sizeof work->output_storage);
    work->options.interface_name = "deskguest0";
    work->options.resolver_text = NULL;
    work->options.upstream_text = "192.0.2.53";
    work->options.playbook_count = 0;
}

void deskimage_work_init(deskimage_work *work) {
    if (work == NULL) {
        return;
    }
    memset(work, 0, sizeof *work);
    deskimage_work_reset(work);
}

static bool deskimage_cli_sink_text(deskimage_sink sink, const char *text, size_t length) {
    if (sink.write == NULL) {
        return false;
    }
    return sink.write(sink.context, text, length);
}

static bool deskimage_cli_emit_error(const deskimage_cli_context *context, const char *message) {
    bool first = deskimage_cli_sink_text(context->err_sink, "deskimage: error: ", 18u);
    size_t length = strlen(message);
    bool second = deskimage_cli_sink_text(context->err_sink, message, length);
    bool third = deskimage_cli_sink_text(context->err_sink, "\n", 1u);
    return first && second && third;
}

bool deskimage_cli_emit_help(const deskimage_cli_context *context) {
    return deskimage_cli_sink_text(context->out_sink, deskimage_help_text,
                                   sizeof deskimage_help_text - 1u);
}

static int deskimage_cli_fail_work(const deskimage_cli_context *context) {
    (void)deskimage_cli_emit_error(context, context->work->error.text);
    return DESKIMAGE_EXIT_ERROR;
}

static bool deskimage_build_output(deskimage_work *work) {
    (void)core_buf_init(&work->output, work->output_storage, sizeof work->output_storage);
    deskimage_render_config config = {
        work->options.interface_name, &work->resolver, &work->upstream, &work->hosts};
    if (!deskimage_render_nftables(&work->output, work->options.interface_name, &work->resolver)) {
        return false;
    }
    core_buf_put_char(&work->output, '\n');
    if (!deskimage_render_dnsmasq(&work->output, &config)) {
        return false;
    }
    core_buf_put_char(&work->output, '\n');
    if (!deskimage_render_counter(&work->output)) {
        return false;
    }
    if (core_buf_overflow(&work->output)) {
        return deskimage_error_bare_text(&work->error, "output too large");
    }
    return true;
}

static bool deskimage_prepare_output(deskimage_work *work) {
    deskimage_options *options = &work->options;
    if (!deskimage_validate_interface(work, core_str_from_cstr(options->interface_name))) {
        return false;
    }
    if (!deskimage_parse_address(work, "resolver", core_str_from_cstr(options->resolver_text),
                                 &work->resolver)) {
        return false;
    }
    if (!deskimage_parse_address(work, "upstream", core_str_from_cstr(options->upstream_text),
                                 &work->upstream)) {
        return false;
    }
    if (!deskimage_load_playbooks(work)) {
        return false;
    }
    deskimage_hosts_sort(&work->hosts);
    return deskimage_build_output(work);
}

static int deskimage_cli_success(const deskimage_cli_context *context) {
    core_str_t built = core_buf_str(&context->work->output);
    if (!deskimage_cli_sink_text(context->out_sink, built.ptr, built.len)) {
        return DESKIMAGE_EXIT_ERROR;
    }
    return DESKIMAGE_EXIT_OK;
}

int deskimage_cli_main(int count, char **arguments, const deskimage_cli_context *context) {
    if (context == NULL || context->work == NULL) {
        return DESKIMAGE_EXIT_ERROR;
    }
    deskimage_work_reset(context->work);
    bool wants_help = false;
    if (!deskimage_parse_cli(context->work, count, arguments, &wants_help)) {
        return deskimage_cli_fail_work(context);
    }
    if (wants_help) {
        return deskimage_cli_emit_help(context) ? DESKIMAGE_EXIT_OK : DESKIMAGE_EXIT_ERROR;
    }
    if (!deskimage_prepare_output(context->work)) {
        return deskimage_cli_fail_work(context);
    }
    return deskimage_cli_success(context);
}
