#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/drv/usekey/tests/usekey_kit.h"
#include "lib/io/posix_rand/posix_rand.h"

extern int symlink(const char *target, const char *path);

enum { REAL_WAIT_MS = 1000, REAL_REPLY_BYTES = 32, REAL_RECV_BYTES = 128 };

static const char gate_name[] = "gate.sock";
static const char link_name[] = "link.sock";
static const char plain_name[] = "plain.file";

static usekey real_key;
static char real_folder[32];
static char real_recv[REAL_RECV_BYTES];
static char real_text[USEMARK_TICKET_SIGNS + 1];

static ports_random_err_t real_pattern(void *context, void *buf, size_t len) {
    (void)context;
    if (len > 0u) memset(buf, 0x11, len);
    return PORTS_RANDOM_OK;
}

static const ports_random_ops_t real_pattern_ops = {real_pattern};

static bool real_enter(void) {
    const char *base = getenv("TMPDIR");
    (void)snprintf(real_folder, sizeof real_folder, "usekey.%d", (int)getpid());
    if (chdir(base != NULL ? base : "/tmp") != 0) return false;
    return mkdir(real_folder, 0700) == 0 && chdir(real_folder) == 0;
}

static void real_leave(ctest_t *test) {
    usekey_close(&real_key);
    (void)unlink(link_name);
    (void)unlink(plain_name);
    (void)unlink(gate_name);
    CHECK_EQ_I64(test, chdir(".."), 0);
    CHECK_EQ_I64(test, rmdir(real_folder), 0);
}

static int32_t real_listen(uint32_t mode) {
    struct sockaddr_un address = {.sun_family = AF_UNIX};
    int32_t listener = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    memcpy(address.sun_path, gate_name, sizeof gate_name);
    (void)unlink(gate_name);
    if (bind(listener, (const struct sockaddr *)(const void *)&address, sizeof address) != 0) return -1;
    if (chmod(gate_name, mode) != 0) return -1;
    return listen(listener, 2) == 0 ? listener : -1;
}

static bool real_open_key(const char *place) {
    usekey_settings settings = {
        .application = USEKEY_KIT_APPLICATION,
        .build = USEKEY_KIT_BUILD,
        .place = place,
        .random = {&real_pattern_ops, NULL},
    };
    return usekey_init(&real_key, &settings);
}

static void real_reply(ctest_t *test, int32_t listener) {
    char reply[REAL_REPLY_BYTES];
    core_buf_t out;
    int32_t conn = accept(listener, NULL, NULL);
    ssize_t got = -1;
    CHECK(test, conn >= 0);
    if (conn < 0) return;
    got = recv(conn, real_recv, sizeof real_recv - 1u, MSG_DONTWAIT);
    CHECK(test, got > 0);
    if (got > 0) {
        real_recv[got] = '\0';
        CHECK(test, memcmp(real_recv, "key 1 3 20811 ", 14) == 0);
    }
    CHECK(test, core_buf_init(&out, reply, sizeof reply));
    core_buf_put_str(&out, core_str_from_cstr("took 3 20811\n"));
    CHECK(test, send(conn, reply, core_buf_len(&out), MSG_NOSIGNAL) == (ssize_t)core_buf_len(&out));
    usekey_turn(&real_key, (usekey_time){REAL_WAIT_MS, USEKEY_KIT_MIDNIGHT});
    CHECK_EQ_U64(test, usekey_why_of(&real_key), USEKEY_FINE);
    CHECK_EQ_I64(test, close(conn), 0);
}

static void check_mode_refused(ctest_t *test, uint32_t mode) {
    int32_t listener = real_listen(mode);
    CHECK(test, listener >= 0);
    CHECK(test, real_open_key(gate_name));
    usekey_turn(&real_key, (usekey_time){0, USEKEY_KIT_MIDNIGHT});
    CHECK_EQ_U64(test, usekey_why_of(&real_key), USEKEY_NOT_PRIVATE);
    CHECK(test, accept(listener, NULL, NULL) < 0);
    usekey_close(&real_key);
    CHECK_EQ_I64(test, close(listener), 0);
}

static void t_a_real_listener_with_mode(ctest_t *test) {
    usekey_person person = {7, USEMARK_STAFF, 2, USEMARK_USE, USEMARK_ON};
    int32_t listener = -1;
    CHECK(test, real_enter());
    listener = real_listen(0600);
    CHECK(test, listener >= 0);
    CHECK(test, real_open_key(gate_name));
    usekey_turn(&real_key, (usekey_time){0, USEKEY_KIT_MIDNIGHT});
    real_reply(test, listener);
    CHECK_EQ_U64(test, usekey_ticket(&real_key, &person, real_text), USEMARK_ON);
    usekey_close(&real_key);
    CHECK_EQ_I64(test, close(listener), 0);
    check_mode_refused(test, 0660);
    check_mode_refused(test, 0606);
    check_mode_refused(test, 0640);
    real_leave(test);
}

static void t_a_plain_file_and_a_link_are_not_used(ctest_t *test) {
    int32_t listener = -1;
    int file = -1;
    CHECK(test, real_enter());
    file = open(plain_name, O_CREAT | O_WRONLY, 0600);
    CHECK(test, file >= 0);
    CHECK_EQ_I64(test, close(file), 0);
    CHECK(test, real_open_key(plain_name));
    usekey_turn(&real_key, (usekey_time){0, USEKEY_KIT_MIDNIGHT});
    CHECK_EQ_U64(test, usekey_why_of(&real_key), USEKEY_NOT_PRIVATE);
    usekey_close(&real_key);
    listener = real_listen(0600);
    CHECK(test, listener >= 0);
    CHECK_EQ_I64(test, symlink(gate_name, link_name), 0);
    CHECK(test, real_open_key(link_name));
    usekey_turn(&real_key, (usekey_time){0, USEKEY_KIT_MIDNIGHT});
    CHECK_EQ_U64(test, usekey_why_of(&real_key), USEKEY_NOT_PRIVATE);
    CHECK(test, accept(listener, NULL, NULL) < 0);
    CHECK_EQ_I64(test, close(listener), 0);
    real_leave(test);
}

static void t_two_real_keys_differ_and_are_not_zero(ctest_t *test) {
    ports_random_t random = prand_port();
    uint8_t first[USEMARK_KEY_BYTES] = {0};
    uint8_t second[USEMARK_KEY_BYTES] = {0};
    CHECK_EQ_U64(test, random.ops->fill(random.ctx, first, sizeof first), PORTS_RANDOM_OK);
    CHECK_EQ_U64(test, random.ops->fill(random.ctx, second, sizeof second), PORTS_RANDOM_OK);
    CHECK(test, !usekey_kit_is_zero(first, sizeof first));
    CHECK(test, !usekey_kit_is_zero(second, sizeof second));
    CHECK(test, memcmp(first, second, sizeof first) != 0);
}

CTEST_SUITE("usekey_real",
            {"a_real_listener_with_mode", t_a_real_listener_with_mode},
            {"a_plain_file_and_a_link_are_not_used", t_a_plain_file_and_a_link_are_not_used},
            {"two_real_keys_differ_and_are_not_zero", t_two_real_keys_differ_and_are_not_zero})
