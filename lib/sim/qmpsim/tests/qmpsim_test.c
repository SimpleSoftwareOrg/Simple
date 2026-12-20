#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/qmpsim/qmpsim.h"

static qmpsim sim;
static char record_room[1024];
static char line_room[256];
static char encode_room[256];
static qmp_codec_scratch scratch;
static qmp_message msg;

static void send_encoded(ctest_t *test, qmp_port port, core_buf_t *enc) {
    core_str_t slice = core_buf_str(enc);
    size_t sent = 0u;
    CHECK_EQ_I64(test, port.ops->send(port.context, slice.ptr, slice.len, &sent), QMP_IO_OK);
    CHECK_EQ_U64(test, sent, slice.len);
}

static void check_handshake_and_events(ctest_t *test, qmp_port port, qmp_msg_buf work) {
    core_buf_t enc;
    CHECK_EQ_I64(test, qmp_port_recv_msg(port, work, &msg), QMP_IO_OK);
    CHECK_EQ_I64(test, msg.kind, QMP_MSG_GREETING);
    CHECK_EQ_U64(test, msg.version.major, 8);
    CHECK(test, core_buf_init(&enc, encode_room, sizeof encode_room));
    CHECK_EQ_I64(test, qmp_encode_capabilities(&enc), QMP_CODEC_OK);
    send_encoded(test, port, &enc);
    CHECK_EQ_I64(test, qmp_port_recv_msg(port, work, &msg), QMP_IO_OK);
    CHECK_EQ_I64(test, msg.kind, QMP_MSG_EVENT);
    CHECK_EQ_STR(test, msg.event.name, "RESUMED");
    CHECK_EQ_I64(test, qmp_port_recv_msg(port, work, &msg), QMP_IO_OK);
    CHECK_EQ_I64(test, msg.kind, QMP_MSG_RETURN);
}

static void check_inputs_and_screendump(ctest_t *test, qmp_port port, qmp_msg_buf work) {
    core_buf_t enc;
    CHECK(test, core_buf_init(&enc, encode_room, sizeof encode_room));
    CHECK_EQ_I64(test, qmp_encode_abs_move(&enc, 100, 200), QMP_CODEC_OK);
    send_encoded(test, port, &enc);
    CHECK_EQ_I64(test, qmp_port_recv_msg(port, work, &msg), QMP_IO_OK);
    CHECK_EQ_I64(test, msg.kind, QMP_MSG_RETURN);
    CHECK(test, core_buf_init(&enc, encode_room, sizeof encode_room));
    CHECK_EQ_I64(test, qmp_encode_button(&enc, QMP_BTN_LEFT, true), QMP_CODEC_OK);
    send_encoded(test, port, &enc);
    CHECK(test, core_buf_init(&enc, encode_room, sizeof encode_room));
    CHECK_EQ_I64(test, qmp_encode_key(&enc, core_str_from_cstr("ret"), true), QMP_CODEC_OK);
    send_encoded(test, port, &enc);
    CHECK(test, core_buf_init(&enc, encode_room, sizeof encode_room));
    CHECK_EQ_I64(test, qmp_encode_screendump(&enc, core_str_from_cstr("/var/tmp/cap.png")), QMP_CODEC_OK);
    send_encoded(test, port, &enc);
    CHECK_EQ_I64(test, qmp_port_recv_msg(port, work, &msg), QMP_IO_OK);
    CHECK_EQ_I64(test, msg.kind, QMP_MSG_ERROR);
    CHECK_EQ_STR(test, msg.error.error_class, "DeviceNotFound");
}

static void test_scripted_handshake_input_and_screendump(ctest_t *test) {
    const qmpsim_step steps[5] = {
        {QMPSIM_STEP_LINE, core_str_from_cstr("{\"QMP\":{\"version\":{\"qemu\":{\"major\":8,\"minor\":0,\"micro\":1}}}}\n")},
        {QMPSIM_STEP_LINE, core_str_from_cstr("{\"event\":\"RESUMED\",\"timestamp\":{\"seconds\":10,\"microseconds\":5}}\n")},
        {QMPSIM_STEP_LINE, core_str_from_cstr("{\"return\":{}}\n")},
        {QMPSIM_STEP_LINE, core_str_from_cstr("{\"return\":{}}\n")},
        {QMPSIM_STEP_LINE, core_str_from_cstr("{\"error\":{\"class\":\"DeviceNotFound\",\"desc\":\"no screen\"}}\n")}};
    qmpsim_config cfg = {steps, 5, record_room, sizeof record_room, 0, QMP_IO_OK};
    CHECK(test, qmpsim_init(&sim, &cfg));
    qmp_port port = qmpsim_port(&sim);
    qmp_msg_buf work = {line_room, sizeof line_room, &scratch};
    CHECK_EQ_I64(test, port.ops->connect(port.context, core_str_from_cstr("/tmp/sim.qmp")), QMP_IO_OK);
    CHECK(test, qmpsim_is_open(&sim));
    CHECK_EQ_STR(test, qmpsim_last_path(&sim).ptr, "/tmp/sim.qmp");
    check_handshake_and_events(test, port, work);
    check_inputs_and_screendump(test, port, work);
    CHECK_EQ_I64(test, qmp_port_recv_msg(port, work, &msg), QMP_IO_AGAIN);
    CHECK(test, !qmpsim_record_overflow(&sim));
    CHECK(test, core_str_find(qmpsim_recorded(&sim), core_str_from_cstr("\"qmp_capabilities\"")) != CORE_NPOS);
    CHECK(test, core_str_find(qmpsim_recorded(&sim), core_str_from_cstr("\"format\":\"png\"")) != CORE_NPOS);
    CHECK_EQ_U64(test, qmpsim_step_index(&sim), 5);
    CHECK_EQ_I64(test, port.ops->close(port.context), QMP_IO_OK);
    CHECK(test, !qmpsim_is_open(&sim));
}

static void test_peer_closes_midway_and_errors(ctest_t *test) {
    const qmpsim_step steps[4] = {
        {QMPSIM_STEP_AGAIN, {NULL, 0}},
        {QMPSIM_STEP_LINE, core_str_from_cstr("{\"return\":{}}\n")},
        {QMPSIM_STEP_CLOSE, {NULL, 0}},
        {QMPSIM_STEP_NET_ERR, {NULL, 0}}};
    qmpsim_config cfg = {steps, 4, record_room, sizeof record_room, 0, QMP_IO_OK};
    CHECK(test, qmpsim_init(&sim, &cfg));
    qmp_port port = qmpsim_port(&sim);
    qmp_msg_buf work = {line_room, sizeof line_room, &scratch};
    size_t sent = 0u;
    CHECK_EQ_I64(test, port.ops->connect(port.context, core_str_from_cstr("/tmp/mid.qmp")), QMP_IO_OK);
    CHECK_EQ_I64(test, qmp_port_recv_msg(port, work, &msg), QMP_IO_AGAIN);
    CHECK_EQ_I64(test, qmp_port_recv_msg(port, work, &msg), QMP_IO_OK);
    CHECK_EQ_I64(test, msg.kind, QMP_MSG_RETURN);
    CHECK_EQ_I64(test, qmp_port_recv_msg(port, work, &msg), QMP_IO_CLOSED);
    CHECK_EQ_I64(test, qmp_port_recv_msg(port, work, &msg), QMP_IO_CLOSED);
    CHECK_EQ_I64(test, port.ops->send(port.context, "x", 1, &sent), QMP_IO_NET);
    CHECK_EQ_I64(test, port.ops->close(port.context), QMP_IO_OK);
    CHECK_EQ_I64(test, port.ops->close(port.context), QMP_IO_CLOSED);
}

static void test_overlong_reply_refused_and_record_overflow(ctest_t *test) {
    const qmpsim_step steps[2] = {
        {QMPSIM_STEP_LINE, core_str_from_cstr("0123456789\n")},
        {QMPSIM_STEP_LINE, core_str_from_cstr("ok\n")}};
    char tiny_rec[4];
    char small_out[8];
    size_t out_len = 55u;
    size_t sent = 0u;
    qmpsim_config cfg = {steps, 2, tiny_rec, sizeof tiny_rec, 3, QMP_IO_OK};
    CHECK(test, qmpsim_init(&sim, &cfg));
    qmp_port port = qmpsim_port(&sim);
    CHECK_EQ_I64(test, port.ops->connect(port.context, core_str_from_cstr("/tmp/cap.qmp")), QMP_IO_OK);
    memset(small_out, 'Q', sizeof small_out);
    CHECK_EQ_I64(test, port.ops->recv_line(port.context, small_out, sizeof small_out, &out_len), QMP_IO_TOO_LONG);
    CHECK_EQ_U64(test, out_len, 55);
    CHECK_EQ_U64(test, (unsigned char)small_out[0], 'Q');
    CHECK_EQ_I64(test, port.ops->recv_line(port.context, small_out, sizeof small_out, &out_len), QMP_IO_OK);
    CHECK_EQ_MEM(test, small_out, out_len, "ok", 2);
    CHECK_EQ_I64(test, port.ops->send(port.context, "abcdef", 6, &sent), QMP_IO_OK);
    CHECK_EQ_U64(test, sent, 3);
    CHECK_EQ_I64(test, port.ops->send(port.context, "def", 3, &sent), QMP_IO_OK);
    CHECK(test, qmpsim_record_overflow(&sim));
    CHECK_EQ_MEM(test, qmpsim_recorded(&sim).ptr, qmpsim_recorded(&sim).len, "abcd", 4);
}

static void test_init_and_connect_error(ctest_t *test) {
    qmpsim_config bad_steps = {NULL, 1, NULL, 0, 0, QMP_IO_OK};
    qmpsim_config bad_rec = {NULL, 0, NULL, 8, 0, QMP_IO_OK};
    qmpsim_config fail_conn = {NULL, 0, NULL, 0, 0, QMP_IO_NET};
    CHECK(test, !qmpsim_init(NULL, &fail_conn));
    CHECK(test, !qmpsim_init(&sim, NULL));
    CHECK(test, !qmpsim_init(&sim, &bad_steps));
    CHECK(test, !qmpsim_init(&sim, &bad_rec));
    CHECK(test, qmpsim_init(&sim, &fail_conn));
    qmp_port port = qmpsim_port(&sim);
    CHECK_EQ_I64(test, port.ops->connect(port.context, core_str_from_cstr("/tmp/bad.qmp")), QMP_IO_NET);
    CHECK(test, !qmpsim_is_open(&sim));
}

CTEST_SUITE("qmpsim",
            {"scripted_handshake_input_and_screendump", test_scripted_handshake_input_and_screendump},
            {"peer_closes_midway_and_errors", test_peer_closes_midway_and_errors},
            {"overlong_reply_refused_and_record_overflow", test_overlong_reply_refused_and_record_overflow},
            {"init_and_connect_error", test_init_and_connect_error})
