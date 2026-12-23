#ifndef APPS_FACTORY_OUT_TESTS_OUT_KIT_H
#define APPS_FACTORY_OUT_TESTS_OUT_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/out/factory_out.h"

enum {
    KIT_EV_MAX = 512,
    KIT_QUEUE_MAX = 128,
    KIT_BUF_MAX = 4096,
    KIT_KILLED_MAX = 128,
    KIT_STEP_PRCTL = 1,
    KIT_STEP_GETPPID,
    KIT_STEP_SIGRESET,
    KIT_STEP_OPEN,
    KIT_STEP_DUP2,
    KIT_STEP_CLOSE_RANGE,
    KIT_STEP_CLOSE,
    KIT_STEP_EXECVE,
    KIT_STEP_EXIT,
    KIT_STEP_SETPGID,
    KIT_STEP_FORK,
    KIT_STEP_KILL,
    KIT_STEP_WAIT4,
    KIT_STEP_ACCEPT,
    KIT_STEP_UNLINK,
    KIT_STEP_SEND,
    KIT_STEP_BLOCK_SIG,
    KIT_STEP_POLL_SIG,
    KIT_STEP_WAIT_READ,
    KIT_PARENT_PID = 100
};

typedef struct kit_event_t {
    int32_t kind;
    int64_t first;
    int64_t second;
} kit_event_t;

typedef struct kit_wait_item_t {
    int64_t pid;
    int32_t status;
} kit_wait_item_t;

typedef struct kit_kill_item_t {
    int64_t pid;
    int32_t sig;
} kit_kill_item_t;

typedef struct kit_env_t {
    kit_event_t events[KIT_EV_MAX];
    size_t event_count;
    int64_t parent_pid;
    int64_t ppid_value;
    int64_t next_pid;
    int64_t fork_queue[KIT_QUEUE_MAX];
    size_t fork_pos;
    size_t fork_len;
    int64_t accept_queue[KIT_QUEUE_MAX];
    size_t accept_pos;
    size_t accept_len;
    int64_t sig_queue[KIT_QUEUE_MAX];
    size_t sig_pos;
    size_t sig_len;
    kit_wait_item_t wait_queue[KIT_QUEUE_MAX];
    size_t wait_pos;
    size_t wait_len;
    kit_kill_item_t kills[KIT_KILLED_MAX];
    size_t kill_count;
    int64_t close_range_rc;
    int64_t listen_rc;
    int64_t wait_read_rc;
    int64_t block_sig_rc;
    int64_t execve_rc;
    int64_t prctl_rc;
    int64_t wait_eintr_once;
    int64_t send_eintr_once;
    int64_t read_eintr_once;
    int64_t unlink_eintr_once;
    bool fork_run_child;
    bool log_exists;
    int64_t log_open_rc;
    int64_t log_read_rc;
    bool log_endless;
    bool log_opened;
    const char *log_data;
    size_t log_len;
    size_t log_pos;
    char stderr_buf[KIT_BUF_MAX];
    size_t stderr_len;
    char send_buf[KIT_BUF_MAX];
    size_t send_len;
    uint32_t send_count;
    uint32_t close_conn_count;
    int32_t closed_conns[KIT_QUEUE_MAX];
    uint32_t unlink_count;
    uint32_t sigkill_seen;
    uint32_t sigterm_seen;
    uint32_t sigint_seen;
    uint32_t last_timeout_ms;
    uint32_t listen_mode;
    bool unlinked;
    int64_t active_wait_count;
    int64_t prog_pid;
    bool prog_done;
} kit_env_t;

extern kit_env_t kit_global;
extern const pproc_sys_t kit_proc_sys;
extern const punix_sys_t kit_unix_sys;
extern const pproc_signals_t kit_sig_sys;

void kit_reset(void);
void kit_world(fout_world_t *world);
size_t kit_find_event(int32_t kind, size_t start);
void kit_push_accept(int64_t value);
void kit_push_fork(int64_t value);
void kit_push_sig(int64_t value);
void kit_push_wait(int64_t pid, int32_t status);

#endif
