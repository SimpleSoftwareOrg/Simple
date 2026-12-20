#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#include <fcntl.h>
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
static qmp_codec_scratch scratch;
static qmp_message parsed;
static const char socket_name[] = "qmp_real_test.sock";

static int32_t enter_tmp_dir(void) {
    const char *base = getenv("TMPDIR");
    if (base == NULL || base[0] == '\0') {
        return -1;
    }
    int32_t saved_dir = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (saved_dir < 0) {
        return -1;
    }
    if (chdir(base) != 0) {
        (void)close(saved_dir);
        return -1;
    }
    return saved_dir;
}

static void leave_tmp_dir(ctest_t *test, int32_t saved_dir) {
    if (saved_dir >= 0) {
        CHECK_EQ_I64(test, fchdir(saved_dir), 0);
        CHECK_EQ_I64(test, close(saved_dir), 0);
    }
}

static int32_t listen_unix(const char *path) {
    struct sockaddr_un addr;
    size_t len = strlen(path);
    int32_t desc = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (desc < 0 || len == 0u || len >= sizeof addr.sun_path) {
        if (desc >= 0) {
            (void)close(desc);
        }
        return -1;
    }
    (void)unlink(path);
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    memcpy(addr.sun_path, path, len + 1u);
    if (bind(desc, (const struct sockaddr *)(const void *)&addr, (socklen_t)sizeof addr) != 0 ||
        listen(desc, 2) != 0) {
        (void)close(desc);
        return -1;
    }
    return desc;
}

static int32_t accept_unix_wait(int32_t listen_fd) {
    struct pollfd entry = {listen_fd, POLLIN, 0};
    if (poll(&entry, 1u, 500) <= 0 || (entry.revents & POLLIN) == 0) {
        return -1;
    }
    return accept(listen_fd, NULL, NULL);
}

static void pause_ms(int32_t millis) {
    (void)poll(NULL, 0u, millis);
}

static qmp_io_rc recv_msg_wait(qmp_msg_buf work, qmp_message *out) {
    qmp_io_rc status = QMP_IO_AGAIN;
    for (uint32_t tries = 0u; tries < 250u && status == QMP_IO_AGAIN; tries++) {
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
    if (poll(&entry, 1u, 500) <= 0 || (entry.revents & POLLIN) == 0) {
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

static bool send_caps_step(ctest_t *test, int32_t peer_fd) {
    core_buf_t encode_buf;
    CHECK(test, core_buf_init(&encode_buf, encode_room, sizeof encode_room));
    CHECK_EQ_I64(test, qmp_encode_capabilities(&encode_buf), QMP_CODEC_OK);
    core_str_t caps = core_buf_str(&encode_buf);
    size_t sent = 0u;
    qmp_io_rc send_rc = qmp_io_send(&client, caps.ptr, caps.len, &sent);
    CHECK_EQ_I64(test, send_rc, QMP_IO_OK);
    CHECK_EQ_U64(test, sent, caps.len);
    if (send_rc != QMP_IO_OK) {
        return false;
    }
    bool got_caps = peer_expect_caps(test, peer_fd);
    CHECK(test, got_caps);
    return got_caps;
}

static void run_real_exchange(ctest_t *test, int32_t peer_fd) {
    qmp_msg_buf work = {line_room, sizeof line_room, &scratch};
    bool sent_greeting = peer_send_all(peer_fd, "{\"QMP\":{\"version\":{\"qemu\":{\"major\":8,\"minor\":2,\"micro\":0}}}}\n");
    CHECK(test, sent_greeting);
    qmp_io_rc recv_rc = recv_msg_wait(work, &parsed);
    CHECK_EQ_I64(test, recv_rc, QMP_IO_OK);
    if (!sent_greeting || recv_rc != QMP_IO_OK) {
        return;
    }
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_GREETING);
    if (!send_caps_step(test, peer_fd)) {
        return;
    }
    bool sent_events = peer_send_all(peer_fd, "{\"return\":{}}\n{\"event\":\"SHUTDOWN\"}\n");
    CHECK(test, sent_events);
    if (!sent_events) {
        return;
    }
    CHECK_EQ_I64(test, recv_msg_wait(work, &parsed), QMP_IO_OK);
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_RETURN);
    CHECK_EQ_I64(test, recv_msg_wait(work, &parsed), QMP_IO_OK);
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_EVENT);
    CHECK_EQ_STR(test, parsed.event.name, "SHUTDOWN");
}

static void run_real_session(ctest_t *test, int32_t listen_fd) {
    qmp_msg_buf work = {line_room, sizeof line_room, &scratch};
    size_t sent = 0u;
    bool init_ok = qmp_io_init_real(&client, rx_room, sizeof rx_room);
    CHECK(test, init_ok);
    if (!init_ok) {
        return;
    }
    qmp_io_rc conn_rc = qmp_io_connect(&client, core_str_from_cstr(socket_name));
    CHECK_EQ_I64(test, conn_rc, QMP_IO_OK);
    if (conn_rc != QMP_IO_OK) {
        if (qmp_io_fd(&client) >= 0) {
            (void)qmp_io_close(&client);
        }
        return;
    }
    int32_t peer_fd = accept_unix_wait(listen_fd);
    CHECK(test, peer_fd >= 0);
    if (peer_fd >= 0) {
        run_real_exchange(test, peer_fd);
        (void)close(peer_fd);
        CHECK_EQ_I64(test, recv_msg_wait(work, &parsed), QMP_IO_CLOSED);
        CHECK_EQ_I64(test, qmp_io_send(&client, "x", 1, &sent), QMP_IO_NET);
    }
    CHECK_EQ_I64(test, qmp_io_close(&client), QMP_IO_OK);
}

static void test_real_unix_round_trip_and_close(ctest_t *test) {
    (void)signal(SIGPIPE, SIG_DFL);
    int32_t saved_dir = enter_tmp_dir();
    CHECK(test, saved_dir >= 0);
    if (saved_dir < 0) {
        return;
    }
    int32_t listen_fd = listen_unix(socket_name);
    CHECK(test, listen_fd >= 0);
    if (listen_fd >= 0) {
        run_real_session(test, listen_fd);
        (void)close(listen_fd);
        (void)unlink(socket_name);
    }
    leave_tmp_dir(test, saved_dir);
}

static void test_real_connect_missing_socket_fails(ctest_t *test) {
    int32_t saved_dir = enter_tmp_dir();
    CHECK(test, saved_dir >= 0);
    if (saved_dir < 0) {
        return;
    }
    (void)unlink(socket_name);
    CHECK(test, qmp_io_init_real(&client, rx_room, sizeof rx_room));
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr(socket_name)), QMP_IO_NET);
    CHECK(test, !qmp_io_is_open(&client));
    leave_tmp_dir(test, saved_dir);
}

CTEST_SUITE("qmp_io_real",
            {"real_unix_round_trip_and_close", test_real_unix_round_trip_and_close},
            {"real_connect_missing_socket_fails", test_real_connect_missing_socket_fails})
