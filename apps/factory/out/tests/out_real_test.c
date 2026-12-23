#include <asm/fcntl.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/factory/out/factory_out.h"
#include "ctest/ctest.h"

static const char real_proxy_once[] =
    "#!/bin/sh\n"
    "IFS= read -r req\n"
    "printf '2025-01-31T09:30:00Z shop.example 443 allowed\\n' >> \"$4\"\n"
    "exit 0\n";
static const char real_proxy_stays[] =
    "#!/bin/sh\n"
    "printf '2025-01-31T09:30:00Z shop.example 443 allowed\\n' >> \"$4\"\n"
    "exec sleep 60\n";
static char real_dir[FOUT_PATH_MAX + 1];
static char real_sock[FOUT_PATH_MAX + 16];
static char real_hosts[FOUT_PATH_MAX + 16];
static char real_log[FOUT_PATH_MAX + 16];
static char real_proxy[FOUT_PATH_MAX + 16];
static char real_ready[FOUT_PATH_MAX + 16];
static fout_state_t real_state;

static bool real_write_file(const char *path, const char *text, mode_t mode) {
    int64_t desc = pproc_sys_libc.open(NULL, path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, (int32_t)mode);
    int32_t desc32 = 0;
    if (!pproc_int32_of(desc, &desc32) || desc32 < 0) {
        return false;
    }
    size_t len = strlen(text);
    int64_t put = pproc_sys_libc.write(NULL, desc32, text, len);
    return pproc_sys_libc.close(NULL, desc) == 0 && put == (int64_t)len;
}

static bool real_prepare(const char *proxy_text) {
    (void)snprintf(real_dir, sizeof real_dir, "/tmp/fo_%d", (int)getpid());
    if (mkdir(real_dir, 0700) != 0) {
        return false;
    }
    (void)snprintf(real_sock, sizeof real_sock, "%s/s.sock", real_dir);
    (void)snprintf(real_hosts, sizeof real_hosts, "%s/hosts", real_dir);
    (void)snprintf(real_log, sizeof real_log, "%s/log", real_dir);
    (void)snprintf(real_proxy, sizeof real_proxy, "%s/proxy.sh", real_dir);
    (void)snprintf(real_ready, sizeof real_ready, "%s/ready", real_dir);
    if (!real_write_file(real_hosts, "shop.example\n", 0600)) {
        return false;
    }
    return real_write_file(real_proxy, proxy_text, 0700);
}

static void real_cleanup(void) {
    (void)unlink(real_sock);
    (void)unlink(real_hosts);
    (void)unlink(real_log);
    (void)unlink(real_proxy);
    (void)unlink(real_ready);
    (void)rmdir(real_dir);
}

static int real_connect_wait(void) {
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    memcpy(addr.sun_path, real_sock, strlen(real_sock) + 1u);
    for (int tries = 0; tries < 200; tries++) {
        int sock = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (sock >= 0 && connect(sock, (const struct sockaddr *)&addr, sizeof addr) == 0) {
            return sock;
        }
        if (sock >= 0) {
            (void)close(sock);
        }
        (void)poll(NULL, 0, 10);
    }
    return -1;
}

static bool real_wait_file(const char *path) {
    struct stat info;
    for (int tries = 0; tries < 200; tries++) {
        if (stat(path, &info) == 0 && info.st_size > 0) {
            return true;
        }
        (void)poll(NULL, 0, 10);
    }
    return false;
}

static void real_child_main(int read_pipe) {
    static char *env_list[] = {"PATH=/usr/bin:/bin", NULL};
    char *prog_argv[4] = {"/bin/sh", "-c", "cat >/dev/null; exit 7", NULL};
    fout_world_t world = {&pproc_sys_libc, NULL, &punix_sys_libc, NULL, &pproc_signals_libc, NULL, env_list};
    fout_options_t opts = {real_sock, real_hosts, real_log, real_proxy, prog_argv, 3};
    bool dup_ok = dup2(read_pipe, 0) == 0;
    (void)close(read_pipe);
    if (!dup_ok) {
        _exit(FOUT_EXIT_FAIL);
    }
    _exit((int)fout_run(&real_state, &world, &opts));
}

static void real_end_to_end(ctest_t *test) {
    int gate_pipe[2] = {-1, -1};
    CHECK(test, real_prepare(real_proxy_once));
    CHECK_EQ_I64(test, pipe(gate_pipe), 0);
    pid_t child = fork();
    if (child == 0) {
        (void)close(gate_pipe[1]);
        real_child_main(gate_pipe[0]);
    }
    (void)close(gate_pipe[0]);
    int sock = real_connect_wait();
    CHECK(test, sock >= 0);
    if (sock >= 0) {
        CHECK_EQ_I64(test, write(sock, "hello\n", 6u), 6);
        (void)close(sock);
    }
    CHECK(test, real_wait_file(real_log));
    (void)close(gate_pipe[1]);
    int status = 0;
    CHECK_EQ_I64(test, waitpid(child, &status, 0), child);
    CHECK(test, WIFEXITED(status));
    CHECK_EQ_I64(test, WEXITSTATUS(status), 7);
    CHECK_EQ_I64(test, punix_sys_libc.lstat_kind(NULL, real_sock), -(int64_t)ENOENT);
    real_cleanup();
}

static void real_run_until_killed(void) {
    static char *env_list[] = {"PATH=/usr/bin:/bin", NULL};
    static char script[] = "echo up > \"$0\"; exec sleep 60";
    char *prog_argv[5] = {"/bin/sh", "-c", script, real_ready, NULL};
    fout_world_t world = {&pproc_sys_libc, NULL, &punix_sys_libc, NULL, &pproc_signals_libc, NULL, env_list};
    fout_options_t opts = {real_sock, real_hosts, real_log, real_proxy, prog_argv, 4};
    _exit((int)fout_run(&real_state, &world, &opts));
}

static void real_caller_until_killed(void) {
    if (fork() == 0) {
        (void)prctl(PR_SET_PDEATHSIG, SIGKILL);
        real_run_until_killed();
    }
    (void)poll(NULL, 0, 60000);
    _exit(0);
}

static void check_all_die(ctest_t *test, void (*start)(void), int below) {
    CHECK(test, real_prepare(real_proxy_stays));
    CHECK_EQ_I64(test, prctl(PR_SET_CHILD_SUBREAPER, 1), 0);
    pid_t child = fork();
    if (child == 0) {
        start();
    }
    int sock = real_connect_wait();
    CHECK(test, sock >= 0 && real_wait_file(real_log) && real_wait_file(real_ready));
    CHECK_EQ_I64(test, pproc_sys_libc.kill(NULL, child, SIGKILL), 0);
    for (int num = 0; num <= below; num++) {
        int status = 0;
        CHECK(test, waitpid(-1, &status, 0) > 0);
        CHECK(test, WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL);
    }
    CHECK_EQ_I64(test, waitpid(-1, NULL, 0), -1);
    if (sock >= 0) {
        (void)close(sock);
    }
    real_cleanup();
}

static void real_killed_factory_out_takes_both(ctest_t *test) {
    check_all_die(test, real_run_until_killed, 2);
}

static void real_killed_caller_takes_all(ctest_t *test) {
    check_all_die(test, real_caller_until_killed, 3);
}

static void real_bad_usage(ctest_t *test) {
    static char *env_list[] = {NULL};
    char *argv[2] = {"factory-out", "--bad"};
    CHECK_EQ_I64(test, fout_main(2, argv, env_list), FOUT_EXIT_USAGE);
}

CTEST_SUITE("out_real",
    {"end_to_end", real_end_to_end},
    {"killed_factory_out_takes_both", real_killed_factory_out_takes_both},
    {"killed_caller_takes_all", real_killed_caller_takes_all},
    {"bad_usage", real_bad_usage})
