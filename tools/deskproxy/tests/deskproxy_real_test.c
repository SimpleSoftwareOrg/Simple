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

#include "ctest/ctest.h"
#include "tools/deskproxy/deskproxy.h"

enum { REAL_PATH = 64, REAL_WORDS = 8, REAL_BIG = 3000000, REAL_WAIT_MS = 5000 };

static char real_folder[REAL_PATH];
static char real_hosts[REAL_PATH + 8];
static char real_log[REAL_PATH + 8];
static char real_site[REAL_PATH + 8];
static char real_seen[REAL_BIG + 1024];
static char real_block[65536];

static bool real_file(const char *path, const char *text) {
    FILE *stream = fopen(path, "wb");
    if (stream == NULL) {
        return false;
    }
    bool written = fputs(text, stream) >= 0;
    return fclose(stream) == 0 && written;
}

static bool real_begin(void) {
    (void)snprintf(real_folder, sizeof real_folder, "/tmp/deskproxy_real_%d", (int)getpid());
    if (mkdir(real_folder, 0700) != 0) {
        return false;
    }
    (void)snprintf(real_hosts, sizeof real_hosts, "%s/hosts", real_folder);
    (void)snprintf(real_log, sizeof real_log, "%s/log", real_folder);
    (void)snprintf(real_site, sizeof real_site, "%s/site", real_folder);
    return real_file(real_hosts, "form.test.example\n");
}

static void real_end(void) {
    (void)unlink(real_hosts);
    (void)unlink(real_log);
    (void)unlink(real_site);
    (void)rmdir(real_folder);
}

static int real_listen(void) {
    struct sockaddr_un place = {.sun_family = AF_UNIX};
    int listener = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    memcpy(place.sun_path, real_site, strlen(real_site) + 1u);
    const void *address = &place;
    if (listener < 0 || bind(listener, address, sizeof place) != 0 || listen(listener, 1) != 0) {
        return -1;
    }
    return listener;
}

static bool real_readable(int sock) {
    struct pollfd entry = {sock, POLLIN, 0};
    return poll(&entry, 1, REAL_WAIT_MS) > 0;
}

static size_t real_read_all(int sock) {
    size_t used = 0;
    while (used < sizeof real_seen - 1u && real_readable(sock)) {
        ssize_t got = read(sock, real_seen + used, sizeof real_seen - 1u - used);
        if (got <= 0) {
            break;
        }
        used += (size_t)got;
    }
    real_seen[used] = '\0';
    return used;
}

static bool real_send(int sock, const char *bytes, size_t length) {
    size_t used = 0;
    while (used < length) {
        ssize_t put = send(sock, bytes + used, length - used, MSG_NOSIGNAL);
        if (put <= 0) {
            return false;
        }
        used += (size_t)put;
    }
    return true;
}

static char **real_arguments(void) {
    static char words[REAL_WORDS][REAL_PATH + 8];
    static char *arguments[REAL_WORDS];
    const char *given[REAL_WORDS] = {"deskproxy", "--hosts", real_hosts, "--log", real_log, "--test-host",
                                     "form.test.example", real_site};
    for (size_t index = 0; index < REAL_WORDS; index++) {
        (void)snprintf(words[index], sizeof words[index], "%s", given[index]);
        arguments[index] = words[index];
    }
    return arguments;
}

static pid_t real_start(int guest[2]) {
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, guest) != 0) {
        return -1;
    }
    pid_t child = fork();
    if (child == 0) {
        bool placed = dup2(guest[1], 0) == 0 && dup2(guest[1], 1) == 1 && dup2(guest[1], 2) == 2;
        (void)close(guest[0]);
        (void)close(guest[1]);
        _exit(placed ? (int)deskproxy_start(REAL_WORDS, real_arguments()) : 9);
    }
    (void)close(guest[1]);
    return child;
}

static int real_exit(pid_t child) {
    int status = -1;
    if (waitpid(child, &status, 0) != child || !WIFEXITED(status)) {
        return -1;
    }
    return WEXITSTATUS(status);
}

static bool real_log_has(const char *text) {
    char line[256] = "";
    FILE *stream = fopen(real_log, "rb");
    if (stream == NULL) {
        return false;
    }
    size_t length = fread(line, 1u, sizeof line - 1u, stream);
    line[length] = '\0';
    return fclose(stream) == 0 && strstr(line, text) == line + 20 && strchr(line, '\n') == line + length - 1u;
}

static void real_page(ctest_t *test) {
    static const char request[] = "GET http://form.test.example/first HTTP/1.1\r\nHost: form.test.example\r\n\r\n";
    int guest[2];
    CHECK(test, real_begin());
    int listener = real_listen();
    pid_t child = real_start(guest);
    CHECK(test, listener >= 0 && child > 0);
    CHECK(test, real_send(guest[0], request, sizeof request - 1u));
    CHECK_EQ_I64(test, shutdown(guest[0], SHUT_WR), 0);
    CHECK(test, real_readable(listener));
    int site = accept(listener, NULL, NULL);
    CHECK_EQ_U64(test, real_read_all(site), sizeof request - 1u);
    CHECK_EQ_STR(test, real_seen, request);
    CHECK(test, real_send(site, "HTTP/1.1 200 OK\r\n\r\npage", 23u));
    (void)close(site);
    (void)real_read_all(guest[0]);
    CHECK_EQ_STR(test, real_seen, "HTTP/1.1 200 OK\r\n\r\npage");
    CHECK_EQ_I64(test, real_exit(child), 0);
    CHECK(test, real_log_has(" form.test.example 80 allowed\n"));
    (void)close(guest[0]);
    (void)close(listener);
    real_end();
}

static bool real_send_big(int sock) {
    memset(real_block, 'k', sizeof real_block);
    size_t left = REAL_BIG;
    while (left > 0u) {
        size_t part = left < sizeof real_block ? left : sizeof real_block;
        if (!real_send(sock, real_block, part)) {
            return false;
        }
        left -= part;
    }
    return true;
}

static void real_tunnel(ctest_t *test) {
    static const char answer[] = "HTTP/1.1 200 Connection established\r\n\r\n";
    int guest[2];
    CHECK(test, real_begin());
    int listener = real_listen();
    pid_t child = real_start(guest);
    CHECK(test, real_send(guest[0], "CONNECT form.test.example:443 HTTP/1.1\r\n\r\nearly", 47u));
    CHECK(test, real_readable(listener));
    int site = accept(listener, NULL, NULL);
    pid_t sender = fork();
    if (sender == 0) {
        _exit(real_send_big(site) ? 0 : 1);
    }
    CHECK(test, sender > 0);
    CHECK_EQ_I64(test, read(site, real_seen, 100u), 5);
    CHECK_EQ_MEM(test, real_seen, 5u, "early", 5u);
    (void)close(site);
    CHECK_EQ_I64(test, shutdown(guest[0], SHUT_WR), 0);
    size_t got = real_read_all(guest[0]);
    CHECK_EQ_U64(test, got, REAL_BIG + sizeof answer - 1u);
    CHECK_EQ_MEM(test, real_seen, sizeof answer - 1u, answer, sizeof answer - 1u);
    CHECK_EQ_I64(test, real_exit(sender), 0);
    CHECK_EQ_I64(test, real_exit(child), 0);
    (void)close(guest[0]);
    (void)close(listener);
    real_end();
}

static void real_refusal(ctest_t *test) {
    int guest[2];
    CHECK(test, real_begin());
    CHECK_EQ_I64(test, socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, guest), 0);
    CHECK(test, real_send(guest[0], "CONNECT other.example:443 HTTP/1.1\r\n\r\n", 38u));
    CHECK_EQ_I64(test, shutdown(guest[0], SHUT_WR), 0);
    CHECK_EQ_I64(test, deskproxy_run(REAL_WORDS, real_arguments(), guest[1]), 0);
    (void)close(guest[1]);
    (void)real_read_all(guest[0]);
    CHECK_EQ_STR(test, real_seen, "HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    CHECK(test, real_log_has(" other.example 443 refused not-listed\n"));
    (void)close(guest[0]);
    real_end();
}

static void real_closes_the_rest(ctest_t *test) {
    int guest[2];
    int inherited[2];
    CHECK(test, real_begin());
    CHECK_EQ_I64(test, pipe(inherited), 0);
    pid_t child = real_start(guest);
    CHECK(test, child > 0);
    (void)close(inherited[1]);
    CHECK(test, real_readable(inherited[0]));
    CHECK_EQ_I64(test, waitpid(child, NULL, WNOHANG), 0);
    CHECK_EQ_I64(test, read(inherited[0], real_seen, 1u), 0);
    (void)close(guest[0]);
    CHECK_EQ_I64(test, real_exit(child), 0);
    (void)close(inherited[0]);
    real_end();
}

static void real_wrong_use(ctest_t *test) {
    char name[] = "deskproxy";
    char *arguments[1] = {name};
    CHECK_EQ_I64(test, deskproxy_run(1, arguments, -1), 2);
}

CTEST_SUITE("deskproxy_real", {"page", real_page}, {"tunnel", real_tunnel}, {"refusal", real_refusal},
            {"closes_the_rest", real_closes_the_rest},
            {"wrong_use", real_wrong_use})
