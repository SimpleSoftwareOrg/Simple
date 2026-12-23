#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/factory/relay/factory_relay.h"
#include "ctest/ctest.h"

enum {
    REAL_MI_BYTES = 1048576,
    REAL_WAIT_MS = 5000,
    REAL_CHUNK = 8192
};

static unsigned char real_sent[REAL_MI_BYTES];
static unsigned char real_recv[REAL_MI_BYTES];
static unsigned char real_echo_buf[REAL_CHUNK];
static char real_dir[64];
static char real_sock_path[80];
static char real_port_text[16];
static pid_t real_daemon_pid;
static bool real_first_fork;
static pproc_sys_t real_proc_wrap;

static int64_t real_fork_capture(void *ctx) {
    int64_t pid = pproc_sys_libc.fork(ctx);
    if (real_first_fork) {
        real_first_fork = false;
        if (pid > 0) {
            real_daemon_pid = (pid_t)(pid & INT32_MAX);
        }
    }
    return pid;
}

static bool real_prepare_dir(void) {
    int made = snprintf(real_dir, sizeof real_dir, "/tmp/frelay_%ld", (long)getpid());
    if (made <= 0 || (size_t)made >= sizeof real_dir) {
        return false;
    }
    if (mkdir(real_dir, 0700) != 0) {
        return false;
    }
    int wrote = snprintf(real_sock_path, sizeof real_sock_path, "%s/echo.sock", real_dir);
    return wrote > 0 && (size_t)wrote < sizeof real_sock_path;
}

static uint16_t real_free_port(void) {
    int probe = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (probe < 0) {
        return 0u;
    }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t addr_len = (socklen_t)sizeof addr;
    bool bound = bind(probe, (const struct sockaddr *)(const void *)&addr, sizeof addr) == 0;
    bound = bound && getsockname(probe, (struct sockaddr *)(void *)&addr, &addr_len) == 0;
    (void)close(probe);
    return bound ? ntohs(addr.sin_port) : 0u;
}

static bool real_send_all(int sock_fd, const unsigned char *data, size_t len) {
    size_t pos = 0u;
    while (pos < len) {
        ssize_t put = send(sock_fd, data + pos, len - pos, MSG_NOSIGNAL);
        if (put < 0 && errno == EINTR) {
            continue;
        }
        if (put <= 0) {
            return false;
        }
        pos += (size_t)put;
    }
    return true;
}

static size_t real_recv_exact(int sock_fd, unsigned char *out, size_t target) {
    size_t pos = 0u;
    while (pos < target) {
        struct pollfd entry = {sock_fd, POLLIN, 0};
        if (poll(&entry, 1, REAL_WAIT_MS) <= 0) {
            break;
        }
        ssize_t got = recv(sock_fd, out + pos, target - pos, 0);
        if (got < 0 && errno == EINTR) {
            continue;
        }
        if (got <= 0) {
            break;
        }
        pos += (size_t)got;
    }
    return pos;
}

static void real_echo_conn(int conn_fd) {
    while (true) {
        ssize_t got = recv(conn_fd, real_echo_buf, sizeof real_echo_buf, 0);
        if (got < 0 && errno == EINTR) {
            continue;
        }
        if (got <= 0) {
            break;
        }
        if (!real_send_all(conn_fd, real_echo_buf, (size_t)got)) {
            break;
        }
    }
    (void)close(conn_fd);
}

static int real_echo_listen(void) {
    int listener = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (listener < 0) {
        return -1;
    }
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    memcpy(addr.sun_path, real_sock_path, strlen(real_sock_path) + 1u);
    if (bind(listener, (const struct sockaddr *)(const void *)&addr, sizeof addr) != 0 ||
        listen(listener, 16) != 0) {
        (void)close(listener);
        return -1;
    }
    return listener;
}

static pid_t real_start_echo(int listener) {
    pid_t pid = fork();
    if (pid != 0) {
        return pid;
    }
    while (true) {
        int conn = accept(listener, NULL, NULL);
        if (conn < 0) {
            if (errno == EINTR) {
                continue;
            }
            _exit(1);
        }
        pid_t worker = fork();
        if (worker == 0) {
            (void)close(listener);
            real_echo_conn(conn);
            _exit(0);
        }
        (void)close(conn);
        while (waitpid(-1, NULL, WNOHANG) > 0) {
        }
    }
}

static int real_connect_tcp(uint16_t port) {
    int sock_fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (sock_fd < 0) {
        return -1;
    }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(sock_fd, (const struct sockaddr *)(const void *)&addr, sizeof addr) != 0) {
        (void)close(sock_fd);
        return -1;
    }
    return sock_fd;
}

static void real_stop_pid(pid_t pid) {
    if (pid <= 0) {
        return;
    }
    (void)pproc_sys_libc.kill(NULL, (int64_t)pid, SIGTERM);
    int status = 0;
    for (int tries = 0; tries < 50; tries++) {
        if (waitpid(pid, &status, WNOHANG) == pid) {
            return;
        }
        (void)poll(NULL, 0, 10);
    }
    (void)pproc_sys_libc.kill(NULL, (int64_t)pid, SIGKILL);
    (void)waitpid(pid, &status, 0);
}

static void real_fill_pattern(void) {
    for (size_t index = 0u; index < REAL_MI_BYTES; index++) {
        real_sent[index] = (unsigned char)((index * 73u + 19u) & 255u);
    }
}

static bool real_exchange_big(int main_fd) {
    pid_t sender = fork();
    if (sender == 0) {
        bool sent = real_send_all(main_fd, real_sent, REAL_MI_BYTES);
        (void)shutdown(main_fd, SHUT_WR);
        _exit(sent ? 0 : 1);
    }
    if (sender < 0) {
        return false;
    }
    size_t got = real_recv_exact(main_fd, real_recv, REAL_MI_BYTES);
    int status = -1;
    bool waited = waitpid(sender, &status, 0) == sender && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    return waited && got == REAL_MI_BYTES;
}

static int32_t real_launch_relay(uint16_t port) {
    (void)snprintf(real_port_text, sizeof real_port_text, "%u", (unsigned)port);
    real_proc_wrap = pproc_sys_libc;
    real_proc_wrap.fork = real_fork_capture;
    real_first_fork = true;
    real_daemon_pid = -1;
    factory_relay_world world = {&plis_sys_libc, &punix_sys_libc, &pnet_pair_sys_libc, &real_proc_wrap, NULL};
    char *args[] = {"factory-relay", "--port", real_port_text, "--socket", real_sock_path};
    return factory_relay_run(&world, 5, args);
}

static bool real_check_second(int second_fd) {
    static const unsigned char ping[] = "second-open";
    unsigned char pong[16];
    if (!real_send_all(second_fd, ping, sizeof ping - 1u)) {
        return false;
    }
    size_t got = real_recv_exact(second_fd, pong, sizeof ping - 1u);
    return got == sizeof ping - 1u && memcmp(pong, ping, sizeof ping - 1u) == 0;
}

static void real_cleanup(int first_fd, int second_fd, pid_t echo_pid) {
    if (first_fd >= 0) {
        (void)close(first_fd);
    }
    if (second_fd >= 0) {
        (void)close(second_fd);
    }
    real_stop_pid(real_daemon_pid);
    real_stop_pid(echo_pid);
    (void)unlink(real_sock_path);
    (void)rmdir(real_dir);
}

static void real_check_pair(ctest_t *test, uint16_t port, pid_t echo_pid) {
    int first_fd = real_connect_tcp(port);
    int second_fd = real_connect_tcp(port);
    CHECK(test, first_fd >= 0 && second_fd >= 0);
    real_fill_pattern();
    CHECK(test, real_exchange_big(first_fd));
    CHECK_EQ_MEM(test, real_recv, REAL_MI_BYTES, real_sent, REAL_MI_BYTES);
    CHECK(test, real_check_second(second_fd));
    real_cleanup(first_fd, second_fd, echo_pid);
}

static void real_echo_one_mib(ctest_t *test) {
    CHECK(test, real_prepare_dir());
    int listener = real_echo_listen();
    CHECK(test, listener >= 0);
    pid_t echo_pid = real_start_echo(listener);
    (void)close(listener);
    uint16_t port = real_free_port();
    CHECK(test, echo_pid > 0 && port > 0u);
    CHECK_EQ_I64(test, real_launch_relay(port), 0);
    CHECK(test, real_daemon_pid > 0);
    real_check_pair(test, port, echo_pid);
    CHECK(test, pproc_sys_libc.kill(NULL, (int64_t)real_daemon_pid, 0) < 0);
}

CTEST_SUITE("factory_relay_real", {"echo_one_mib", real_echo_one_mib})
