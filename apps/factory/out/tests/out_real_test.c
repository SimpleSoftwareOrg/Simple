#include <asm/fcntl.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/factory/out/factory_out.h"
#include "ctest/ctest.h"

static char real_dir[FOUT_PATH_MAX + 1];
static char real_sock[FOUT_PATH_MAX + 16];
static char real_hosts[FOUT_PATH_MAX + 16];
static char real_log[FOUT_PATH_MAX + 16];
static char real_proxy[FOUT_PATH_MAX + 16];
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

static bool real_prepare(void) {
    (void)snprintf(real_dir, sizeof real_dir, "/tmp/fo_%d", (int)getpid());
    if (mkdir(real_dir, 0700) != 0) {
        return false;
    }
    (void)snprintf(real_sock, sizeof real_sock, "%s/s.sock", real_dir);
    (void)snprintf(real_hosts, sizeof real_hosts, "%s/hosts", real_dir);
    (void)snprintf(real_log, sizeof real_log, "%s/log", real_dir);
    (void)snprintf(real_proxy, sizeof real_proxy, "%s/proxy.sh", real_dir);
    static const char proxy_text[] =
        "#!/bin/sh\n"
        "IFS= read -r req\n"
        "printf '2025-01-31T09:30:00Z shop.example 443 allowed\\n' >> \"$4\"\n"
        "exit 0\n";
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

static bool real_wait_log(void) {
    struct stat info;
    for (int tries = 0; tries < 200; tries++) {
        if (stat(real_log, &info) == 0 && info.st_size > 0) {
            return true;
        }
        (void)poll(NULL, 0, 10);
    }
    return false;
}

static void real_child_main(int read_pipe) {
    static char *env_list[] = {"PATH=/usr/bin:/bin", NULL};
    char *prog_argv[4] = {"/bin/sh", "-c", "cat >/dev/null; exit 7", NULL};
    fout_world_t world = {&pproc_sys_libc, NULL, &punix_sys_libc, NULL, &fout_sys_libc, NULL, env_list};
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
    CHECK(test, real_prepare());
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
    CHECK(test, real_wait_log());
    (void)close(gate_pipe[1]);
    int status = 0;
    CHECK_EQ_I64(test, waitpid(child, &status, 0), child);
    CHECK(test, WIFEXITED(status));
    CHECK_EQ_I64(test, WEXITSTATUS(status), 7);
    CHECK_EQ_I64(test, punix_sys_libc.lstat_kind(NULL, real_sock), -(int64_t)ENOENT);
    real_cleanup();
}

static void real_bad_usage(ctest_t *test) {
    static char *env_list[] = {NULL};
    char *argv[2] = {"factory-out", "--bad"};
    CHECK_EQ_I64(test, fout_main(2, argv, env_list), FOUT_EXIT_USAGE);
}

CTEST_SUITE("out_real",
    {"end_to_end", real_end_to_end},
    {"bad_usage", real_bad_usage})
