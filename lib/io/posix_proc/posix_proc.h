#ifndef POSIX_PROC_POSIX_PROC_H
#define POSIX_PROC_POSIX_PROC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/resource.h>

typedef struct pproc_limits_t {
    uint64_t memory_bytes;
    uint64_t cpu_ms;
    uint64_t process_count;
} pproc_limits_t;

typedef struct pproc_exit_t {
    int32_t status;
    int32_t signal_number;
    uint64_t user_time_us;
    uint64_t system_time_us;
    uint64_t max_rss_bytes;
} pproc_exit_t;

typedef struct pproc_wait_t {
    int32_t status;
    uint64_t user_time_us;
    uint64_t system_time_us;
    uint64_t max_rss_bytes;
} pproc_wait_t;

typedef struct pproc_buffer_t {
    void *memory;
    size_t capacity;
} pproc_buffer_t;

typedef struct pproc_start_t {
    const char *program;
    char *const *argv;
    char *const *environment;
    int32_t cwd_fd;
    pproc_limits_t limits;
} pproc_start_t;

typedef struct pproc_piece_t {
    const void *memory;
    size_t length;
} pproc_piece_t;

typedef struct pproc_sys_t {
    int64_t (*getpid)(void *ctx);
    int64_t (*getppid)(void *ctx);
    int64_t (*pipe2)(void *ctx, int32_t fds[2], int32_t flags);
    int64_t (*fork)(void *ctx);
    int64_t (*execve)(void *ctx, const char *path, char *const argv[], char *const envp[]);
    int64_t (*exit)(void *ctx, int32_t code);
    int64_t (*close)(void *ctx, int64_t descriptor);
    int64_t (*close_range)(void *ctx, uint32_t first, uint32_t last, int32_t flags);
    int64_t (*getrlimit)(void *ctx, int32_t resource, struct rlimit *limit);
    int64_t (*setrlimit)(void *ctx, int32_t resource, const struct rlimit *limit);
    int64_t (*fcntl)(void *ctx, int32_t descriptor, int32_t command, int32_t argument);
    int64_t (*read)(void *ctx, int32_t descriptor, void *buffer, size_t capacity);
    int64_t (*write)(void *ctx, int32_t descriptor, const void *buffer, size_t length);
    int64_t (*open)(void *ctx, const char *path, int32_t flags, int32_t mode);
    int64_t (*dup2)(void *ctx, int64_t old_fd, int64_t new_fd);
    int64_t (*fchdir)(void *ctx, int32_t descriptor);
    int64_t (*setpgid)(void *ctx, int64_t pid, int64_t pgid);
    int64_t (*prctl)(void *ctx, int32_t option, int64_t argument);
    int64_t (*sigprocmask_reset)(void *ctx);
    int64_t (*sigaction_default)(void *ctx, int32_t signal_number);
    int64_t (*kill)(void *ctx, int64_t pid, int32_t signal_number);
    int64_t (*wait4)(void *ctx, int64_t pid, int32_t options, pproc_wait_t *out);
    int64_t (*waitid)(void *ctx, int64_t id_type, int64_t identifier, int32_t options);
    int64_t (*pidfd_open)(void *ctx, int64_t pid, int32_t flags);
} pproc_sys_t;

extern const pproc_sys_t pproc_sys_libc;

enum { PPROC_TAG_VALUE_MAX = 48 };

typedef struct pproc_found_t {
    int64_t group;
    uint32_t value_len;
    uint32_t reserved;
    char value[PPROC_TAG_VALUE_MAX];
} pproc_found_t;

typedef int64_t (*pproc_scan_fn)(void *ctx, const char *tag, pproc_found_t *found, uint32_t capacity);

__attribute__((warn_unused_result)) int64_t pproc_scan_libc(void *ctx, const char *tag, pproc_found_t *found, uint32_t capacity);

typedef enum {
    PPROC_OK = 0,
    PPROC_AGAIN,
    PPROC_ERR,
    PPROC_ARG
} pproc_rc_t;

typedef enum {
    PPROC_STDOUT = 0,
    PPROC_STDERR = 1
} pproc_stream_t;

typedef struct pproc_t {
    const pproc_sys_t *sys;
    void *sys_ctx;
    int64_t pid;
    int64_t pidfd;
    int32_t out_fd;
    int32_t err_fd;
    int32_t error_fd;
    int32_t kill_phase;
    int64_t error_number;
    bool exit_recorded;
    int32_t in_fd;
    uint64_t kill_started_ms;
    pproc_exit_t exit_info;
} pproc_t;

__attribute__((warn_unused_result)) bool pproc_init(pproc_t *proc, const pproc_sys_t *sys, void *sys_ctx);
__attribute__((warn_unused_result)) bool pproc_init_real(pproc_t *proc);
__attribute__((warn_unused_result)) bool pproc_int32_of(int64_t value, int32_t *out);
__attribute__((warn_unused_result)) pproc_rc_t pproc_start(pproc_t *proc, const pproc_start_t *spec);
__attribute__((warn_unused_result)) pproc_rc_t pproc_start_with_input(pproc_t *proc, const pproc_start_t *spec);
__attribute__((warn_unused_result)) pproc_rc_t pproc_start_poll(pproc_t *proc);
__attribute__((warn_unused_result)) pproc_rc_t pproc_read(pproc_t *proc, pproc_stream_t stream, pproc_buffer_t buffer, size_t *out_len);
__attribute__((warn_unused_result)) pproc_rc_t pproc_write(pproc_t *proc, pproc_piece_t piece, size_t *written);
__attribute__((warn_unused_result)) pproc_rc_t pproc_end_input(pproc_t *proc);
void pproc_drop_input(pproc_t *proc);
__attribute__((warn_unused_result)) pproc_rc_t pproc_poll_exit(pproc_t *proc, pproc_exit_t *out);
__attribute__((warn_unused_result)) pproc_rc_t pproc_kill_step(pproc_t *proc, uint64_t now_ms, uint64_t grace_ms);
void pproc_kill_ask(pproc_t *proc, uint64_t now_ms, uint64_t grace_ms);
void pproc_kill_now(pproc_t *proc, uint64_t now_ms);
__attribute__((warn_unused_result)) pproc_rc_t pproc_close(pproc_t *proc);
void pproc_drop(pproc_t *proc);
__attribute__((warn_unused_result)) int64_t pproc_pid(const pproc_t *proc);
__attribute__((warn_unused_result)) int64_t pproc_error(const pproc_t *proc);

#endif
