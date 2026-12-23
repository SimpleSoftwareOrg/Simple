#include <stdio.h>

#include "lib/io/posix_proc/posix_proc.h"
#include "tools/deskproxy/src/deskproxy_internal.h"

static const char usage_line[] =
    "usage: deskproxy --hosts FILE --log FILE [--test-host NAME.test.example SOCKET], every path absolute\n";

static deskproxy_work run_work;

static void deskproxy_note_file(void *context, const deskproxy_record *record) {
    const deskproxy_options *options = context;
    deskproxy_log_append(options->log_path, record);
}

int32_t deskproxy_run(int32_t count, char **arguments, int32_t guest) {
    if (!deskproxy_options_read(count, arguments, &run_work.options)) {
        (void)fputs(usage_line, stderr);
        return DESKPROXY_EXIT_USAGE;
    }
    run_work.world = (deskproxy_world){deskproxy_resolve, &pnet_sys_libc, &pnet_pair_sys_libc, &punix_sys_libc, NULL};
    run_work.note = (deskproxy_note){&run_work.options, deskproxy_note_file};
    (void)deskproxy_hosts_load(run_work.options.hosts_path, &run_work.hosts);
    (void)deskproxy_serve(&run_work, guest);
    return DESKPROXY_EXIT_OK;
}

int32_t deskproxy_start(int32_t count, char **arguments) {
    if (pproc_sys_libc.close_range(NULL, 3u, UINT32_MAX, 0) < 0) {
        return DESKPROXY_EXIT_HOST;
    }
    return deskproxy_run(count, arguments, 0);
}
