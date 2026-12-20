#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/qmp/tests/kit.h"

static qmp_kit fake;
static qmp_io client;
static char rx_room[128];
static char line_room[128];
static qmp_codec_scratch scratch;
static qmp_message msg;

static bool init_fake(char *buf, size_t cap) {
    qmp_io_config config = {&qmp_kit_sys, &fake, buf, cap};
    return qmp_io_init(&client, &config);
}

static void test_init_and_arg_checks(ctest_t *test) {
    qmp_kit_init(&fake);
    qmp_sys broken = qmp_kit_sys;
    broken.recv = NULL;
    qmp_io_config no_sys = {NULL, &fake, rx_room, sizeof rx_room};
    qmp_io_config bad_sys = {&broken, &fake, rx_room, sizeof rx_room};
    qmp_io_config no_buf = {&qmp_kit_sys, &fake, NULL, 16};
    qmp_io_config zero_cap = {&qmp_kit_sys, &fake, rx_room, 0};
    qmp_io_config good = {&qmp_kit_sys, &fake, rx_room, sizeof rx_room};
    CHECK(test, !qmp_io_init(NULL, &good));
    CHECK(test, !qmp_io_init(&client, NULL));
    CHECK(test, !qmp_io_init(&client, &no_sys));
    CHECK(test, !qmp_io_init(&client, &bad_sys));
    CHECK(test, !qmp_io_init(&client, &no_buf));
    CHECK(test, !qmp_io_init(&client, &zero_cap));
    CHECK(test, qmp_io_init(&client, &good));
    CHECK(test, !qmp_io_is_open(&client));
    CHECK_EQ_I64(test, qmp_io_fd(&client), -1);
    CHECK_EQ_U64(test, QMP_SOCKET_PATH_MAX, 107);
}

static void test_connect_immediate_and_path_limits(ctest_t *test) {
    qmp_kit_init(&fake);
    CHECK(test, init_fake(rx_room, sizeof rx_room));
    char too_long[109];
    memset(too_long, 'a', 108);
    too_long[108] = '\0';
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr("")), QMP_IO_ARG);
    CHECK_EQ_I64(test, qmp_io_connect(&client, (core_str_t){"a\0b", 3}), QMP_IO_ARG);
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr(too_long)), QMP_IO_ARG);
    CHECK_EQ_U64(test, fake.socket_calls, 0);
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr("/tmp/fake.qmp")), QMP_IO_OK);
    CHECK(test, qmp_io_is_open(&client));
    CHECK_EQ_I64(test, qmp_io_fd(&client), 7);
    CHECK_EQ_STR(test, fake.last_path, "/tmp/fake.qmp");
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr("/tmp/other.qmp")), QMP_IO_OPEN);
    CHECK_EQ_I64(test, qmp_io_close(&client), QMP_IO_OK);
    CHECK_EQ_U64(test, fake.close_calls, 1);
    CHECK_EQ_I64(test, qmp_io_close(&client), QMP_IO_CLOSED);
}

static void test_connect_inprogress_then_open(ctest_t *test) {
    qmp_kit_init(&fake);
    fake.connect_ret = -(int64_t)EINPROGRESS;
    fake.poll_ret = 0;
    CHECK(test, init_fake(rx_room, sizeof rx_room));
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr("/tmp/wait.qmp")), QMP_IO_AGAIN);
    CHECK(test, !qmp_io_is_open(&client));
    CHECK_EQ_I64(test, qmp_io_fd(&client), 7);
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr("/tmp/wait.qmp")), QMP_IO_AGAIN);
    CHECK_EQ_U64(test, fake.poll_calls, 1);
    fake.poll_ret = 1;
    fake.so_error_ret = 0;
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr("/tmp/wait.qmp")), QMP_IO_OK);
    CHECK(test, qmp_io_is_open(&client));
    CHECK_EQ_U64(test, fake.socket_calls, 1);
}

static void test_connect_inprogress_failure_closes_once(ctest_t *test) {
    qmp_kit_init(&fake);
    fake.connect_ret = -(int64_t)EINPROGRESS;
    fake.poll_ret = 1;
    fake.so_error_ret = ECONNREFUSED;
    CHECK(test, init_fake(rx_room, sizeof rx_room));
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr("/tmp/fail.qmp")), QMP_IO_AGAIN);
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr("/tmp/fail.qmp")), QMP_IO_NET);
    CHECK(test, !qmp_io_is_open(&client));
    CHECK_EQ_U64(test, fake.close_calls, 1);
}

static void test_send_partial_and_errors(ctest_t *test) {
    qmp_kit_init(&fake);
    fake.send_chunk = 3;
    CHECK(test, init_fake(rx_room, sizeof rx_room));
    size_t sent = 0u;
    CHECK_EQ_I64(test, qmp_io_send(&client, "hello\n", 6, &sent), QMP_IO_CLOSED);
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr("/tmp/s.qmp")), QMP_IO_OK);
    CHECK_EQ_I64(test, qmp_io_send(&client, "hello\n", 6, &sent), QMP_IO_OK);
    CHECK_EQ_U64(test, sent, 3);
    fake.send_ret = -(int64_t)EAGAIN;
    CHECK_EQ_I64(test, qmp_io_send(&client, "lo\n", 3, &sent), QMP_IO_AGAIN);
    fake.send_ret = -(int64_t)EPIPE;
    CHECK_EQ_I64(test, qmp_io_send(&client, "lo\n", 3, &sent), QMP_IO_NET);
    CHECK_EQ_I64(test, qmp_io_send(&client, NULL, 3, &sent), QMP_IO_ARG);
}

static void test_recv_partial_chunks_and_multiple_lines(ctest_t *test) {
    qmp_kit_init(&fake);
    fake.recv_chunk = 5;
    qmp_kit_push_rx(&fake, "{\"return\":{}}\r\n{\"event\":\"STOP\"}\n");
    CHECK(test, init_fake(rx_room, sizeof rx_room));
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr("/tmp/r.qmp")), QMP_IO_OK);
    qmp_msg_buf work = {line_room, sizeof line_room, &scratch};
    qmp_io_rc status = QMP_IO_AGAIN;
    for (uint32_t step = 0u; step < 10u && status == QMP_IO_AGAIN; step++) {
        status = qmp_port_recv_msg(qmp_io_port(&client), work, &msg);
    }
    CHECK_EQ_I64(test, status, QMP_IO_OK);
    CHECK_EQ_I64(test, msg.kind, QMP_MSG_RETURN);
    status = QMP_IO_AGAIN;
    for (uint32_t step = 0u; step < 10u && status == QMP_IO_AGAIN; step++) {
        status = qmp_port_recv_msg(qmp_io_port(&client), work, &msg);
    }
    CHECK_EQ_I64(test, status, QMP_IO_OK);
    CHECK_EQ_I64(test, msg.kind, QMP_MSG_EVENT);
    CHECK_EQ_STR(test, msg.event.name, "STOP");
}

static void test_recv_refuses_overlong_line_never_cuts(ctest_t *test) {
    char small_rx[16];
    char small_out[8];
    size_t out_len = 99u;
    qmp_kit_init(&fake);
    qmp_kit_push_rx(&fake, "0123456789\nok\n");
    CHECK(test, init_fake(small_rx, sizeof small_rx));
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr("/tmp/l.qmp")), QMP_IO_OK);
    memset(small_out, 'Z', sizeof small_out);
    CHECK_EQ_I64(test, qmp_io_recv_line(&client, small_out, sizeof small_out, &out_len), QMP_IO_TOO_LONG);
    CHECK_EQ_U64(test, out_len, 99);
    CHECK_EQ_U64(test, (unsigned char)small_out[0], 'Z');
    CHECK_EQ_I64(test, qmp_io_recv_line(&client, small_out, sizeof small_out, &out_len), QMP_IO_OK);
    CHECK_EQ_MEM(test, small_out, out_len, "ok", 2);
}

static void test_recv_discards_line_longer_than_rx_cap(ctest_t *test) {
    char tiny_rx[8];
    char out_buf[16];
    size_t out_len = 77u;
    qmp_kit_init(&fake);
    qmp_kit_push_rx(&fake, "abcdefghijklmnopqrs\nyes\n");
    CHECK(test, init_fake(tiny_rx, sizeof tiny_rx));
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr("/tmp/d.qmp")), QMP_IO_OK);
    CHECK_EQ_I64(test, qmp_io_recv_line(&client, out_buf, sizeof out_buf, &out_len), QMP_IO_TOO_LONG);
    CHECK_EQ_I64(test, qmp_io_recv_line(&client, out_buf, sizeof out_buf, &out_len), QMP_IO_TOO_LONG);
    CHECK_EQ_I64(test, qmp_io_recv_line(&client, out_buf, sizeof out_buf, &out_len), QMP_IO_TOO_LONG);
    CHECK_EQ_I64(test, qmp_io_recv_line(&client, out_buf, sizeof out_buf, &out_len), QMP_IO_OK);
    CHECK_EQ_U64(test, out_len, 3);
    CHECK_EQ_MEM(test, out_buf, out_len, "yes", 3);
}

static void test_recv_eof_and_bad_msg(ctest_t *test) {
    qmp_kit_init(&fake);
    fake.recv_eof = true;
    qmp_kit_push_rx(&fake, "not-json\n");
    CHECK(test, init_fake(rx_room, sizeof rx_room));
    CHECK_EQ_I64(test, qmp_io_connect(&client, core_str_from_cstr("/tmp/e.qmp")), QMP_IO_OK);
    qmp_msg_buf work = {line_room, sizeof line_room, &scratch};
    CHECK_EQ_I64(test, qmp_port_recv_msg(qmp_io_port(&client), work, &msg), QMP_IO_BAD_MSG);
    CHECK_EQ_I64(test, qmp_port_recv_msg(qmp_io_port(&client), work, &msg), QMP_IO_CLOSED);
    fake.recv_err = -(int64_t)ECONNRESET;
    CHECK_EQ_I64(test, qmp_port_recv_msg(qmp_io_port(&client), work, &msg), QMP_IO_NET);
}

CTEST_SUITE("qmp_io",
            {"init_and_arg_checks", test_init_and_arg_checks},
            {"connect_immediate_and_path_limits", test_connect_immediate_and_path_limits},
            {"connect_inprogress_then_open", test_connect_inprogress_then_open},
            {"connect_inprogress_failure_closes_once", test_connect_inprogress_failure_closes_once},
            {"send_partial_and_errors", test_send_partial_and_errors},
            {"recv_partial_chunks_and_multiple_lines", test_recv_partial_chunks_and_multiple_lines},
            {"recv_refuses_overlong_line_never_cuts", test_recv_refuses_overlong_line_never_cuts},
            {"recv_discards_line_longer_than_rx_cap", test_recv_discards_line_longer_than_rx_cap},
            {"recv_eof_and_bad_msg", test_recv_eof_and_bad_msg})
