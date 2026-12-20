#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/qmp/qmp_io.h"

static qmp_io client;
static char rx_room[256];
static char line_room[256];
static char encode_room[128];
static char peer_cmd_buf[128];
static char real_sock_path[128];
static qmp_codec_scratch scratch;
static qmp_message parsed;

static bool build_sock_path(char *out, size_t cap) {
    const char *base = getenv("TMPDIR");
    if (base == NULL || base[0] == '\0') {
        base = "/tmp";
    }
    const char suffix[] = "/qmp_real_test.sock";
    size_t base_len = strlen(base);
    size_t suf_len = sizeof suffix;
    if (base_len + suf_len > cap || base_len + suf_len - 1u > QMP_SOCKET_PATH_MAX) {
        return false;
    }
    memcpy(out, base, base_len);
    memcpy(out + base_len, suffix, suf_len);
    return true;
}

static int32_t listen_unix(const char *path) {
    struct sockaddr_un addr;
    size_t len = strlen(path);
    int32_t desc = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (desc < 0 || len >= sizeof addr.sun_path) {
        if (desc >= 0) {
            close(desc);
        }
        return -1;
    }
    (void)unlink(path);
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    memcpy(addr.sun_path, path, len + 1u);
    if (bind(desc, (const struct sockaddr *)(const void *)&addr, (socklen_t)sizeof addr) != 0 ||
        listen(desc, 2) != 0) {
        close(desc);
        return -1;
    }
    return desc;
}

static void pause_ms(int32_t millis) {
    (void)poll(NULL, 0u, millis);
}

static qmp_io_rc recv_msg_wait(qmp_msg_buf work, qmp_message *out) {
    qmp_io_rc status = QMP_IO_AGAIN;
    for (uint32_t tries = 0u; tries < 500u && status == QMP_IO_AGAIN; tries++) {
        status = qmp_port_recv_msg(qmp_io_port(&client), work, out);
        if (status == QMP_IO_AGAIN) {
            pause_ms(1);
        }
    }
    return status;
}

static bool peer_send_all(int32_t peer_fd, const char *text) {
    size_t len = strlen(text);
    ssize_t wrote = write(peer_fd, text, len);
    return wrote == (ssize_t)len;
}

static bool peer_expect_caps(ctest_t *test, int32_t peer_fd) {
    struct pollfd entry = {peer_fd, POLLIN, 0};
    if (poll(&entry, 1u, 1000) <= 0) {
        return false;
    }
    ssize_t got = read(peer_fd, peer_cmd_buf, sizeof peer_cmd_buf - 1u);
    if (got <= 0) {
        return false;
    }
    peer_cmd_buf[got] = '\0';
    CHECK_EQ_STR(test, peer_cmd_buf, "{\"execute\":\"qmp_capabilities\"}\n");
    return true;
}

static void run_real_exchange(ctest_t *test, int32_t peer_fd) {
    core_buf_t encode_buf;
    qmp_msg_buf work = {line_room, sizeof line_room, &scratch};
    CHECK(test, peer_send_all(peer_fd, "{\"QMP\":{\"version\":{\"qemu\":{\"major\":8,\"minor\":2,\"micro\":0}}}}\n"));
    CHECK_EQ_I64(test, recv_msg_wait(work, &parsed), QMP_IO_OK);
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_GREETING);
    CHECK(test, core_buf_init(&encode_buf, encode_room, sizeof encode_room));
    CHECK_EQ_I64(test, qmp_encode_capabilities(&encode_buf), QMP_CODEC_OK);
    core_str_t caps = core_buf_str(&encode_buf);
    size_t sent = 0u;
    CHECK_EQ_I64(test, qmp_io_send(&client, caps.ptr, caps.len, &sent), QMP_IO_OK);
    CHECK_EQ_U64(test, sent, caps.len);
    CHECK(test, peer_expect_caps(test, peer_fd));
    CHECK(test, peer_send_all(peer_fd, "{\"return\":{}}\n{\"event\":\"SHUTDOWN\"}\n"));
    CHECK_EQ_I64(test, recv_msg_wait(work, &parsed), QMP_IO_OK);
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_RETURN);
    CHECK_EQ_I64(test, recv_msg_wait(work, &parsed), QMP_IO_OK);
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_EVENT);
    CHECK_EQ_STR(test, parsed.event.name, "SHUTDOWN");
}

static void test_real_unix_round_trip_and_close(ctest_t *test) {
    qmp_msg_buf work = {line_room, sizeof line_room, &scratch};
    size_t sent = 0u;
    (void)signal(SIGPIPE, SIG_DFL);
    CHECK(test, build_sock_path(real_sock_path, sizeof real_sock_path));
    int32_t listen_fd = listen_unix(real_sock_path);
    CHECK(test, listen_fd >= 0);
    CHECK(test, qmp_io_init_real(&client, rx_room, sizeof rx_room));
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr(real_sock_path)), QMP_IO_OK);
    int32_t peer_fd = accept(listen_fd, NULL, NULL);
    CHECK(test, peer_fd >= 0);
    run_real_exchange(test, peer_fd);
    close(peer_fd);
    CHECK_EQ_I64(test, recv_msg_wait(work, &parsed), QMP_IO_CLOSED);
    CHECK_EQ_I64(test, qmp_io_send(&client, "x", 1, &sent), QMP_IO_NET);
    CHECK_EQ_I64(test, qmp_io_close(&client), QMP_IO_OK);
    close(listen_fd);
    (void)unlink(real_sock_path);
}

static void test_real_connect_missing_socket_fails(ctest_t *test) {
    CHECK(test, build_sock_path(real_sock_path, sizeof real_sock_path));
    (void)unlink(real_sock_path);
    CHECK(test, qmp_io_init_real(&client, rx_room, sizeof rx_room));
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr(real_sock_path)), QMP_IO_NET);
    CHECK(test, !qmp_io_is_open(&client));
}

CTEST_SUITE("qmp_io_real",
            {"real_unix_round_trip_and_close", test_real_unix_round_trip_and_close},
            {"real_connect_missing_socket_fails", test_real_connect_missing_socket_fails})
