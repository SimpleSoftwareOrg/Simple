#ifndef POSIX_PROC_TESTS_KIT_H
#define POSIX_PROC_TESTS_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_proc/posix_proc.h"

enum {
    K_PIPE2 = 1,
    K_FORK,
    K_EXECVE,
    K_EXIT,
    K_CLOSE,
    K_CLOSE_RANGE,
    K_GETRLIMIT,
    K_SETRLIMIT,
    K_FCNTL,
    K_READ,
    K_WRITE,
    K_OPEN,
    K_DUP2,
    K_FCHDIR,
    K_SETPGID,
    K_GETPID,
    K_GETPPID,
    K_PRCTL,
    K_SIGPROCMASK_RESET,
    K_SIGACTION_DEFAULT,
    K_KILL,
    K_WAIT4,
    K_WAITID,
    K_PIDFD_OPEN,
    K_KIND_COUNT
};

enum {
    K_EVENT_MAX = 256,
    K_SCRIPT_MAX = 16,
    K_PATH_MAX = 128,
    K_DATA_MAX = 16,
    K_PARENT_PID = 1000,
    K_CHILD_PID = 2000,
    K_PIDFD = 30,
    K_OPEN_FD = 20,
    K_FIRST_FD = 10,
    K_RLIMIT_VALUE = 32
};

typedef struct kit_script_t {
    int64_t values[K_SCRIPT_MAX];
    size_t count;
    size_t calls;
} kit_script_t;

typedef struct kit_event_t {
    int kind;
    int64_t first;
    int64_t second;
    int64_t third;
} kit_event_t;

typedef struct kit_state_t {
    kit_event_t events[K_EVENT_MAX];
    size_t event_count;
    int bad_context;
    kit_script_t scripts[K_KIND_COUNT];
    int next_fd;
    int64_t wait_status;
    uint64_t wait_user_us;
    uint64_t wait_sys_us;
    uint64_t wait_rss_bytes;
    uint64_t rlimit_value;
    unsigned char read_data[K_DATA_MAX];
    size_t read_data_count;
    char exec_path[K_PATH_MAX];
    char open_path[K_PATH_MAX];
    char *const *exec_argv;
    char *const *exec_environment;
} kit_state_t;

kit_state_t *pproc_kit_state(void);
int *pproc_kit_token_ptr(void);
extern const pproc_sys_t pproc_kit_sys;

void pproc_kit_reset(void);
void pproc_kit_set(int kind, const int64_t *values, size_t count);
size_t pproc_kit_count(int kind);
size_t pproc_kit_nth(int kind, size_t index);
int pproc_kit_matches(const int *kinds, size_t count);
size_t pproc_kit_closed(int64_t *values, size_t capacity);
void pproc_kit_set_read_data(const void *bytes, size_t count);

#endif
