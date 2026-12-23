#ifndef APPS_FACTORY_OUT_FACTORY_OUT_H
#define APPS_FACTORY_OUT_FACTORY_OUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_proc/posix_proc.h"
#include "lib/io/posix_unix/posix_unix.h"

enum {
    FOUT_MAX_PROXY = 32,
    FOUT_MAX_PAIRS = 32,
    FOUT_MAX_ARGS = 256,
    FOUT_PATH_MAX = 107,
    FOUT_LINE_MAX = 256,
    FOUT_TOKEN_MAX = 257,
    FOUT_LOG_MAX_BYTES = 10485760,
    FOUT_LOG_CHUNK = 4096,
    FOUT_SUMMARY_MAX = 32768,
    FOUT_WAIT_MSEC = 200,
    FOUT_EXIT_USAGE = 64,
    FOUT_EXIT_FAIL = 70,
    FOUT_EXIT_CHILD = 127,
    FOUT_EXIT_SIG_BASE = 128,
    FOUT_BYTE_MIN = 32,
    FOUT_BYTE_MAX = 126
};

typedef struct out_sys_t {
    int64_t (*block_signals)(void *ctx);
    int64_t (*poll_signal)(void *ctx);
} out_sys_t;

extern const out_sys_t fout_sys_libc;

typedef struct fout_options_t {
    char *socket_path;
    char *hosts_path;
    char *log_path;
    char *proxy_path;
    char *const *program_argv;
    int32_t program_argc;
} fout_options_t;

typedef struct fout_pair_t {
    char name[FOUT_TOKEN_MAX];
    char reason[FOUT_TOKEN_MAX];
    uint64_t count;
} fout_pair_t;

typedef struct fout_summary_t {
    uint64_t allowed;
    uint64_t refused;
    uint64_t busy;
    uint64_t more;
    uint64_t unreadable;
    uint32_t pair_count;
    bool no_log_file;
    bool line_bad;
    size_t line_len;
    char line_buf[FOUT_LINE_MAX];
    fout_pair_t pairs[FOUT_MAX_PAIRS];
} fout_summary_t;

typedef struct fout_world_t {
    const pproc_sys_t *proc;
    void *proc_ctx;
    const punix_sys_t *unix_sys;
    void *unix_ctx;
    const out_sys_t *sig;
    void *sig_ctx;
    char *const *envp;
} fout_world_t;

typedef struct fout_state_t {
    const fout_world_t *world;
    const fout_options_t *options;
    punix_t listener;
    int32_t slot_fds[1];
    int32_t wait_fds[2];
    int64_t parent_pid;
    int64_t program_pid;
    int32_t program_status;
    bool program_exited;
    bool sent_term;
    bool sent_int;
    int64_t proxy_pids[FOUT_MAX_PROXY];
    uint32_t proxy_count;
    fout_summary_t summary;
} fout_state_t;

bool fout_options_read(int32_t argc, char *const *argv, fout_options_t *out);
void fout_count_reset(fout_summary_t *summary);
void out_count(fout_summary_t *summary, const unsigned char *data, size_t len);
void fout_count_finish(fout_summary_t *summary);
size_t fout_count_format(const fout_summary_t *summary, char *out, size_t cap);
void fout_count_read_file(const pproc_sys_t *proc, void *proc_ctx, const char *path, fout_summary_t *summary);
int64_t fout_run(fout_state_t *state, const fout_world_t *world, const fout_options_t *options);
int32_t fout_main(int32_t argc, char *const *argv, char *const *envp);

#endif
