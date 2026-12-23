#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/resource.h>

#include "apps/factory/out/src/out_internal.h"

static char fout_flag_hosts[] = "--hosts";
static char fout_flag_log[] = "--log";
static char *const fout_proxy_env[1] = {NULL};

static int64_t fout_child_close_loop(const fout_world_t *world) {
    struct rlimit limit;
    int64_t res = world->proc->getrlimit(world->proc_ctx, RLIMIT_NOFILE, &limit);
    if (res < 0) {
        return res;
    }
    int64_t last = limit.rlim_cur > (rlim_t)UINT32_MAX ? (int64_t)UINT32_MAX : (int64_t)limit.rlim_cur;
    for (int64_t desc = 3; desc <= last; desc++) {
        (void)world->proc->close(world->proc_ctx, desc);
    }
    return 0;
}

static int64_t fout_child_close_rest(const fout_world_t *world) {
    int64_t res = world->proc->close_range(world->proc_ctx, 3u, UINT32_MAX, 0);
    if (res >= 0) {
        return 0;
    }
    if (res == -(int64_t)ENOSYS) {
        return fout_child_close_loop(world);
    }
    return res;
}

static int64_t fout_child_guard(const fout_world_t *world, int64_t parent_pid) {
    int64_t res = world->proc->sigprocmask_reset(world->proc_ctx);
    if (res < 0) {
        return res;
    }
    res = world->proc->prctl(world->proc_ctx, PR_SET_PDEATHSIG, SIGKILL);
    if (res < 0) {
        return res;
    }
    int64_t ppid = world->proc->getppid(world->proc_ctx);
    if (ppid < 0) {
        return ppid;
    }
    return ppid == parent_pid ? 0 : -(int64_t)ESRCH;
}

static int64_t fout_proxy_stdio(const fout_world_t *world, int32_t conn) {
    int64_t res = world->proc->dup2(world->proc_ctx, conn, 0);
    if (res < 0) {
        return res;
    }
    int64_t null_desc = world->proc->open(world->proc_ctx, "/dev/null", O_WRONLY, 0);
    if (null_desc < 0) {
        return null_desc;
    }
    res = world->proc->dup2(world->proc_ctx, null_desc, 1);
    if (res < 0) {
        return res;
    }
    return world->proc->dup2(world->proc_ctx, null_desc, 2);
}

int64_t fout_child_exec(const fout_world_t *world, int64_t parent_pid, const char *program, char *const *argv) {
    int64_t res = fout_child_guard(world, parent_pid);
    if (res == 0) {
        res = fout_child_close_rest(world);
    }
    if (res == 0) {
        (void)world->proc->execve(world->proc_ctx, program, argv, world->envp);
    }
    return world->proc->exit(world->proc_ctx, FOUT_EXIT_CHILD);
}

int64_t fout_proxy_exec(const fout_state_t *state, int32_t conn) {
    const fout_options_t *opts = state->options;
    char *argv[6] = {opts->proxy_path, fout_flag_hosts, opts->hosts_path, fout_flag_log, opts->log_path, NULL};
    int64_t res = fout_child_guard(state->world, state->parent_pid);
    if (res == 0) {
        res = fout_proxy_stdio(state->world, conn);
    }
    if (res == 0) {
        res = fout_child_close_rest(state->world);
    }
    if (res == 0) {
        (void)state->world->proc->execve(state->world->proc_ctx, opts->proxy_path, argv, fout_proxy_env);
    }
    return state->world->proc->exit(state->world->proc_ctx, FOUT_EXIT_CHILD);
}
