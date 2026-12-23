#include <errno.h>
#include <signal.h>
#include <string.h>
#include <sys/resource.h>

#include "apps/factory/out/tests/out_kit.h"

kit_env_t kit_global;

static void kit_rec(int32_t kind, int64_t first, int64_t second) {
    if (kit_global.event_count < KIT_EV_MAX) {
        kit_global.events[kit_global.event_count++] = (kit_event_t){kind, first, second};
    }
}

void kit_reset(void) {
    memset(&kit_global, 0, sizeof kit_global);
    kit_global.parent_pid = KIT_PARENT_PID;
    kit_global.ppid_value = KIT_PARENT_PID;
    kit_global.next_pid = 200;
    kit_global.log_exists = true;
    kit_global.log_data = "";
    kit_global.log_len = 0u;
    kit_global.execve_rc = -ENOENT;
}

void kit_world(fout_world_t *world) {
    static char *const env_list[] = {"FAKE_ENV=1", NULL};
    *world = (fout_world_t){&kit_proc_sys, &kit_global, &kit_unix_sys, &kit_global, &kit_sig_sys, &kit_global, env_list};
}

size_t kit_find_event(int32_t kind, size_t start) {
    for (size_t idx = start; idx < kit_global.event_count; idx++) {
        if (kit_global.events[idx].kind == kind) {
            return idx;
        }
    }
    return KIT_EV_MAX;
}

void kit_push_accept(int64_t value) {
    if (kit_global.accept_len < KIT_QUEUE_MAX) {
        kit_global.accept_queue[kit_global.accept_len++] = value;
    }
}

void kit_push_fork(int64_t value) {
    if (kit_global.fork_len < KIT_QUEUE_MAX) {
        kit_global.fork_queue[kit_global.fork_len++] = value;
    }
}

void kit_push_sig(int64_t value) {
    if (kit_global.sig_len < KIT_QUEUE_MAX) {
        kit_global.sig_queue[kit_global.sig_len++] = value;
    }
}

void kit_push_wait(int64_t pid, int32_t status) {
    if (kit_global.wait_len < KIT_QUEUE_MAX) {
        kit_global.wait_queue[kit_global.wait_len++] = (kit_wait_item_t){pid, status};
    }
}

static int64_t kp_getpid(void *ctx) {
    (void)ctx;
    return kit_global.parent_pid;
}

static int64_t kp_getppid(void *ctx) {
    (void)ctx;
    kit_rec(KIT_STEP_GETPPID, kit_global.ppid_value, 0);
    return kit_global.ppid_value;
}

static int64_t kp_pipe2(void *ctx, int32_t pair[2], int32_t flags) {
    (void)ctx;
    (void)pair;
    (void)flags;
    return -ENOSYS;
}

static int64_t kp_fork(void *ctx) {
    (void)ctx;
    kit_rec(KIT_STEP_FORK, kit_global.next_pid, 0);
    if (kit_global.fork_pos < kit_global.fork_len) {
        return kit_global.fork_queue[kit_global.fork_pos++];
    }
    return kit_global.next_pid++;
}

static int64_t kp_execve(void *ctx, const char *path, char *const argv[], char *const envp[]) {
    (void)ctx;
    (void)path;
    (void)argv;
    (void)envp;
    kit_rec(KIT_STEP_EXECVE, 0, 0);
    return kit_global.execve_rc;
}

static int64_t kp_exit(void *ctx, int32_t code) {
    (void)ctx;
    kit_rec(KIT_STEP_EXIT, code, 0);
    return code;
}

static int64_t kp_close(void *ctx, int64_t desc) {
    (void)ctx;
    kit_rec(KIT_STEP_CLOSE, desc, 0);
    return 0;
}

static int64_t kp_close_range(void *ctx, uint32_t first, uint32_t last, int32_t flags) {
    (void)ctx;
    (void)flags;
    kit_rec(KIT_STEP_CLOSE_RANGE, (int64_t)first, (int64_t)last);
    return kit_global.close_range_rc;
}

static int64_t kp_getrlimit(void *ctx, int32_t resource, struct rlimit *limit) {
    (void)ctx;
    (void)resource;
    limit->rlim_cur = 8u;
    limit->rlim_max = 8u;
    return 0;
}

static int64_t kp_setrlimit(void *ctx, int32_t resource, const struct rlimit *limit) {
    (void)ctx;
    (void)resource;
    (void)limit;
    return 0;
}

static int64_t kp_fcntl(void *ctx, int32_t desc, int32_t cmd, int32_t arg) {
    (void)ctx;
    (void)desc;
    (void)cmd;
    (void)arg;
    return 0;
}

static int64_t kp_read(void *ctx, int32_t desc, void *buf, size_t cap) {
    (void)ctx;
    (void)desc;
    if (kit_global.read_eintr_once > 0) {
        kit_global.read_eintr_once--;
        return -EINTR;
    }
    if (kit_global.log_endless) {
        memset(buf, '\n', cap);
        return (int64_t)cap;
    }
    if (kit_global.log_pos >= kit_global.log_len) {
        return kit_global.log_read_rc;
    }
    size_t left = kit_global.log_len - kit_global.log_pos;
    size_t take = left < cap ? left : cap;
    memcpy(buf, kit_global.log_data + kit_global.log_pos, take);
    kit_global.log_pos += take;
    return (int64_t)take;
}

static int64_t kp_write(void *ctx, int32_t desc, const void *buf, size_t len) {
    (void)ctx;
    if (desc == 2 && kit_global.stderr_len < KIT_BUF_MAX) {
        size_t room = KIT_BUF_MAX - kit_global.stderr_len;
        size_t take = len < room ? len : room;
        memcpy(kit_global.stderr_buf + kit_global.stderr_len, buf, take);
        kit_global.stderr_len += take;
    }
    return (int64_t)len;
}

static int64_t kp_open(void *ctx, const char *path, int32_t flags, int32_t mode) {
    (void)ctx;
    (void)flags;
    (void)mode;
    kit_rec(KIT_STEP_OPEN, path != NULL && strcmp(path, "/dev/null") == 0 ? 1 : 2, 0);
    if (path != NULL && strcmp(path, "/dev/null") == 0) {
        return 5;
    }
    if (kit_global.log_open_rc < 0) {
        return kit_global.log_open_rc;
    }
    if (!kit_global.log_exists) {
        return -ENOENT;
    }
    kit_global.log_opened = true;
    kit_global.log_pos = 0u;
    return 6;
}

static int64_t kp_dup2(void *ctx, int64_t old_desc, int64_t new_desc) {
    (void)ctx;
    kit_rec(KIT_STEP_DUP2, old_desc, new_desc);
    return 0;
}

static int64_t kp_fchdir(void *ctx, int32_t desc) {
    (void)ctx;
    (void)desc;
    return 0;
}

static int64_t kp_setpgid(void *ctx, int64_t pid, int64_t pgid) {
    (void)ctx;
    kit_rec(KIT_STEP_SETPGID, pid, pgid);
    return 0;
}

static int64_t kp_prctl(void *ctx, int32_t option, int64_t arg) {
    (void)ctx;
    kit_rec(KIT_STEP_PRCTL, option, arg);
    return kit_global.prctl_rc;
}

static int64_t kp_sigreset(void *ctx) {
    (void)ctx;
    kit_rec(KIT_STEP_SIGRESET, 0, 0);
    return 0;
}

static int64_t kp_sigdfl(void *ctx, int32_t sig) {
    (void)ctx;
    (void)sig;
    return 0;
}

static int64_t kp_kill(void *ctx, int64_t pid, int32_t sig) {
    (void)ctx;
    kit_rec(KIT_STEP_KILL, pid, sig);
    if (kit_global.kill_count < KIT_KILLED_MAX) {
        kit_global.kills[kit_global.kill_count++] = (kit_kill_item_t){pid, sig};
    }
    if (sig == SIGKILL) {
        kit_global.sigkill_seen++;
    } else if (sig == SIGTERM) {
        kit_global.sigterm_seen++;
    } else if (sig == SIGINT) {
        kit_global.sigint_seen++;
    }
    return 0;
}

static int64_t kp_wait4(void *ctx, int64_t pid, int32_t options, pproc_wait_t *out) {
    (void)ctx;
    kit_rec(KIT_STEP_WAIT4, pid, options);
    if (kit_global.wait_eintr_once > 0) {
        kit_global.wait_eintr_once--;
        return -EINTR;
    }
    if (kit_global.wait_pos < kit_global.wait_len) {
        kit_wait_item_t item = kit_global.wait_queue[kit_global.wait_pos++];
        if (item.pid <= 0) {
            return item.pid;
        }
        memset(out, 0, sizeof *out);
        out->status = item.status;
        return item.pid;
    }
    return options == 0 ? -ECHILD : 0;
}

static int64_t kp_waitid(void *ctx, int64_t id_type, int64_t ident, int32_t options) {
    (void)ctx;
    (void)id_type;
    (void)ident;
    (void)options;
    return 0;
}

static int64_t kp_pidfd(void *ctx, int64_t pid, int32_t flags) {
    (void)ctx;
    (void)pid;
    (void)flags;
    return -ENOSYS;
}

const pproc_sys_t kit_proc_sys = {
    kp_getpid, kp_getppid, kp_pipe2, kp_fork, kp_execve, kp_exit, kp_close, kp_close_range,
    kp_getrlimit, kp_setrlimit, kp_fcntl, kp_read, kp_write, kp_open, kp_dup2, kp_fchdir,
    kp_setpgid, kp_prctl, kp_sigreset, kp_sigdfl, kp_kill, kp_wait4, kp_waitid, kp_pidfd
};

static int64_t ku_socket(void *ctx) {
    (void)ctx;
    return kit_global.listen_rc < 0 ? kit_global.listen_rc : 4;
}

static int64_t ku_zero_path(void *ctx, const char *path) {
    (void)ctx;
    (void)path;
    return 0;
}

static int64_t ku_bind(void *ctx, int sock, const char *path) {
    (void)ctx;
    (void)sock;
    (void)path;
    return 0;
}

static int64_t ku_listen(void *ctx, int sock, int backlog) {
    (void)ctx;
    (void)sock;
    (void)backlog;
    return 0;
}

static int64_t ku_connect(void *ctx, int sock, const char *path) {
    (void)ctx;
    (void)sock;
    (void)path;
    return -ECONNREFUSED;
}

static int64_t ku_lstat(void *ctx, const char *path) {
    (void)ctx;
    (void)path;
    return -ENOENT;
}

static int64_t ku_chmod(void *ctx, const char *path, uint32_t mode) {
    (void)ctx;
    (void)path;
    kit_global.listen_mode = mode;
    return 0;
}

static int64_t ku_rename(void *ctx, const char *old_path, const char *new_path) {
    (void)ctx;
    (void)old_path;
    (void)new_path;
    return 0;
}

static int64_t ku_unlink(void *ctx, const char *path) {
    (void)ctx;
    (void)path;
    if (kit_global.unlink_eintr_once > 0) {
        kit_global.unlink_eintr_once--;
        return -EINTR;
    }
    kit_rec(KIT_STEP_UNLINK, 0, 0);
    kit_global.unlink_count++;
    kit_global.unlinked = true;
    return 0;
}

static int64_t ku_accept(void *ctx, int sock) {
    (void)ctx;
    (void)sock;
    if (kit_global.accept_pos < kit_global.accept_len) {
        int64_t val = kit_global.accept_queue[kit_global.accept_pos++];
        kit_rec(KIT_STEP_ACCEPT, val, 0);
        return val;
    }
    return -EAGAIN;
}

static int64_t ku_recv(void *ctx, int sock, void *buf, size_t cap) {
    (void)ctx;
    (void)sock;
    (void)buf;
    (void)cap;
    return 0;
}

static int64_t ku_send(void *ctx, int sock, const void *buf, size_t len) {
    (void)ctx;
    (void)sock;
    kit_rec(KIT_STEP_SEND, sock, (int64_t)len);
    if (kit_global.send_eintr_once > 0) {
        kit_global.send_eintr_once--;
        return -EINTR;
    }
    if (kit_global.send_len < KIT_BUF_MAX) {
        size_t room = KIT_BUF_MAX - kit_global.send_len;
        size_t take = len < room ? len : room;
        memcpy(kit_global.send_buf + kit_global.send_len, buf, take);
        kit_global.send_len += take;
    }
    kit_global.send_count++;
    return (int64_t)len;
}

static int64_t ku_close(void *ctx, int sock) {
    (void)ctx;
    if (kit_global.close_conn_count < KIT_QUEUE_MAX) {
        kit_global.closed_conns[kit_global.close_conn_count++] = sock;
    }
    return 0;
}

static int64_t ku_wait_read(void *ctx, const int *socks, size_t count, uint32_t timeout_ms) {
    (void)ctx;
    (void)socks;
    (void)count;
    kit_rec(KIT_STEP_WAIT_READ, (int64_t)timeout_ms, 0);
    kit_global.last_timeout_ms = timeout_ms;
    if (kit_global.wait_read_rc < 0) {
        int64_t err = kit_global.wait_read_rc;
        kit_global.wait_read_rc = 0;
        return err;
    }
    return kit_global.accept_pos < kit_global.accept_len ? 1 : 0;
}

static int64_t ku_wait_fd(void *ctx, int sock, bool want_write, uint32_t timeout_ms) {
    (void)ctx;
    (void)sock;
    (void)want_write;
    (void)timeout_ms;
    return 0;
}

const punix_sys_t kit_unix_sys = {
    ku_socket, ku_bind, ku_listen, ku_connect, ku_lstat, ku_zero_path, ku_chmod, ku_rename,
    ku_rename, ku_unlink, ku_zero_path, ku_accept, ku_recv, ku_send, ku_close, ku_wait_read, ku_wait_fd
};

static int64_t ks_block(void *ctx) {
    (void)ctx;
    kit_rec(KIT_STEP_BLOCK_SIG, 0, 0);
    return kit_global.block_sig_rc;
}

static int64_t ks_poll(void *ctx) {
    (void)ctx;
    if (kit_global.sig_pos < kit_global.sig_len) {
        int64_t val = kit_global.sig_queue[kit_global.sig_pos++];
        kit_rec(KIT_STEP_POLL_SIG, val, 0);
        return val;
    }
    return 0;
}

const pproc_signals_t kit_sig_sys = {ks_block, ks_poll};
