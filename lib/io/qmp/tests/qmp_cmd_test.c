#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/qmp/qmp_io.h"

static char cmd_room[256];
static char small_room[48];
static char fake_line_room[128];
static qmp_codec_scratch cmd_scratch;
static qmp_message parsed_msg;
static qmp_msg_id parsed_id;

static void qmp_cmd_expect(ctest_t *test, core_buf_t *buf, const char *want) {
    CHECK_EQ_STR(test, core_buf_cstr(buf), want);
    CHECK_EQ_U64(test, core_buf_len(buf), strlen(want));
}

static void t_qmp_cmd_capabilities_exact_bytes(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, cmd_room, sizeof cmd_room));
    CHECK_EQ_I64(test, qmp_cmd_capabilities(&buf, 1u), QMP_CODEC_OK);
    qmp_cmd_expect(test, &buf, "{\"execute\":\"qmp_capabilities\",\"id\":1}\n");
    CHECK(test, core_buf_init(&buf, cmd_room, sizeof cmd_room));
    CHECK_EQ_I64(test, qmp_cmd_capabilities(&buf, UINT64_MAX), QMP_CODEC_OK);
    qmp_cmd_expect(test, &buf, "{\"execute\":\"qmp_capabilities\",\"id\":18446744073709551615}\n");
}

static void t_qmp_cmd_abs_move_exact_bytes(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, cmd_room, sizeof cmd_room));
    CHECK_EQ_I64(test, qmp_cmd_abs_move(&buf, 7u, 1234u, 32767u), QMP_CODEC_OK);
    qmp_cmd_expect(test, &buf,
                   "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
                   "{\"type\":\"abs\",\"data\":{\"axis\":\"x\",\"value\":1234}},"
                   "{\"type\":\"abs\",\"data\":{\"axis\":\"y\",\"value\":32767}}]},\"id\":7}\n");
    CHECK(test, core_buf_init(&buf, cmd_room, sizeof cmd_room));
    CHECK_EQ_I64(test, qmp_cmd_abs_move(&buf, 8u, 32768u, 0u), QMP_CODEC_ARG);
}

static void t_qmp_cmd_button_exact_bytes(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, cmd_room, sizeof cmd_room));
    CHECK_EQ_I64(test, qmp_cmd_button(&buf, 9u, QMP_BTN_LEFT, true), QMP_CODEC_OK);
    qmp_cmd_expect(test, &buf,
                   "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
                   "{\"type\":\"btn\",\"data\":{\"button\":\"left\",\"down\":true}}]},\"id\":9}\n");
    CHECK(test, core_buf_init(&buf, cmd_room, sizeof cmd_room));
    CHECK_EQ_I64(test, qmp_cmd_button(&buf, 10u, QMP_BTN_RIGHT, false), QMP_CODEC_OK);
    qmp_cmd_expect(test, &buf,
                   "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
                   "{\"type\":\"btn\",\"data\":{\"button\":\"right\",\"down\":false}}]},\"id\":10}\n");
}

static void t_qmp_cmd_key_exact_bytes(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, cmd_room, sizeof cmd_room));
    CHECK_EQ_I64(test, qmp_cmd_key(&buf, 11u, core_str_from_cstr("ret"), true), QMP_CODEC_OK);
    qmp_cmd_expect(test, &buf,
                   "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
                   "{\"type\":\"key\",\"data\":{\"key\":{\"type\":\"qcode\",\"data\":\"ret\"},\"down\":true}}]}"
                   ",\"id\":11}\n");
    CHECK(test, core_buf_init(&buf, cmd_room, sizeof cmd_room));
    CHECK_EQ_I64(test, qmp_cmd_key(&buf, 12u, core_str_from_cstr("BAD!"), false), QMP_CODEC_ARG);
}

static void t_qmp_cmd_ups_exact_bytes(ctest_t *test) {
    core_buf_t buf;
    core_str_t key = core_str_from_cstr("ret");
    qmp_button button = QMP_BTN_LEFT;
    qmp_ups ups = {.keys = &key, .buttons = &button, .key_count = 1u, .button_count = 1u};
    CHECK(test, core_buf_init(&buf, cmd_room, sizeof cmd_room));
    CHECK_EQ_I64(test, qmp_cmd_ups(&buf, 14u, &ups), QMP_CODEC_OK);
    qmp_cmd_expect(test, &buf,
                   "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
                   "{\"type\":\"key\",\"data\":{\"key\":{\"type\":\"qcode\",\"data\":\"ret\"},\"down\":false}},"
                   "{\"type\":\"btn\",\"data\":{\"button\":\"left\",\"down\":false}}]},\"id\":14}\n");
}

static void t_qmp_cmd_screendump_exact_bytes(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, cmd_room, sizeof cmd_room));
    CHECK_EQ_I64(test, qmp_cmd_screendump(&buf, 13u, core_str_from_cstr("/var/shots/shot-0000000000000001.png")),
                 QMP_CODEC_OK);
    qmp_cmd_expect(test, &buf,
                   "{\"execute\":\"screendump\",\"arguments\":"
                   "{\"filename\":\"/var/shots/shot-0000000000000001.png\",\"format\":\"png\"},\"id\":13}\n");
}

static void t_qmp_cmd_overflow_and_null(ctest_t *test) {
    core_buf_t buf;
    CHECK_EQ_I64(test, qmp_cmd_capabilities(NULL, 1u), QMP_CODEC_ARG);
    CHECK(test, core_buf_init(&buf, small_room, sizeof small_room));
    CHECK_EQ_I64(test, qmp_cmd_capabilities(&buf, 123456789012345u), QMP_CODEC_OVERFLOW);
    CHECK(test, core_buf_init(&buf, small_room, 32u));
    CHECK_EQ_I64(test, qmp_cmd_capabilities(&buf, 1u), QMP_CODEC_OVERFLOW);
}

static void t_qmp_parse_line_id_valid_and_nested(ctest_t *test) {
    core_str_t line_ok = core_str_from_cstr("{\"return\":{\"id\":99},\"id\":42}\r\n");
    CHECK_EQ_I64(test, qmp_parse_line_id(&cmd_scratch, line_ok, &parsed_msg, &parsed_id), QMP_CODEC_OK);
    CHECK_EQ_I64(test, parsed_msg.kind, QMP_MSG_RETURN);
    CHECK(test, parsed_id.present);
    CHECK_EQ_U64(test, parsed_id.value, 42u);

    core_str_t line_big = core_str_from_cstr("{\"error\":{\"class\":\"GenericError\",\"desc\":\"bad\"},"
                                             "\"id\":18446744073709551615}\n");
    CHECK_EQ_I64(test, qmp_parse_line_id(&cmd_scratch, line_big, &parsed_msg, &parsed_id), QMP_CODEC_OK);
    CHECK_EQ_I64(test, parsed_msg.kind, QMP_MSG_ERROR);
    CHECK(test, parsed_id.present);
    CHECK_EQ_U64(test, parsed_id.value, UINT64_MAX);

    core_str_t line_none = core_str_from_cstr("{\"event\":\"STOP\",\"data\":{\"id\":\"x\"}}\n");
    CHECK_EQ_I64(test, qmp_parse_line_id(&cmd_scratch, line_none, &parsed_msg, &parsed_id), QMP_CODEC_OK);
    CHECK_EQ_I64(test, parsed_msg.kind, QMP_MSG_EVENT);
    CHECK(test, !parsed_id.present);
}

static void t_qmp_parse_line_id_rejects_bad_ids(ctest_t *test) {
    static const char *const bad_lines[] = {
        "{\"return\":{},\"id\":-1}\n",
        "{\"return\":{},\"id\":\"7\"}\n",
        "{\"return\":{},\"id\":01}\n",
        "{\"return\":{},\"id\":1.5}\n",
        "{\"return\":{},\"id\":18446744073709551616}\n",
        "{\"return\":{},\"id\":1,\"id\":2}\n",
    };
    for (size_t idx = 0u; idx < sizeof bad_lines / sizeof bad_lines[0]; idx++) {
        core_str_t line = core_str_from_cstr(bad_lines[idx]);
        CHECK_EQ_I64(test, qmp_parse_line_id(&cmd_scratch, line, &parsed_msg, &parsed_id), QMP_CODEC_INVALID);
        CHECK_EQ_I64(test, parsed_msg.kind, QMP_MSG_NONE);
        CHECK(test, !parsed_id.present);
    }
    core_str_t zero_line = core_str_from_cstr("{\"return\":{},\"id\":0}\n");
    CHECK_EQ_I64(test, qmp_parse_line_id(&cmd_scratch, zero_line, &parsed_msg, &parsed_id), QMP_CODEC_OK);
    CHECK(test, parsed_id.present);
    CHECK_EQ_U64(test, parsed_id.value, 0u);
}

static qmp_io_rc qmp_cmd_fake_recv(void *context, char *out_buf, size_t out_cap, size_t *out_len) {
    const char *reply = context;
    size_t len = strlen(reply);
    if (len > out_cap) {
        return QMP_IO_TOO_LONG;
    }
    memcpy(out_buf, reply, len);
    *out_len = len;
    return QMP_IO_OK;
}

static void t_qmp_port_recv_msg_id_round_trip(ctest_t *test) {
    char sample[] = "{\"return\":{},\"id\":55}";
    char too_big[] = "{\"return\":{},\"id\":55}";
    qmp_port_ops ops = {NULL, NULL, qmp_cmd_fake_recv, NULL};
    qmp_port port = {&ops, sample};
    qmp_msg_buf work = {fake_line_room, sizeof fake_line_room, &cmd_scratch};
    CHECK_EQ_I64(test, qmp_port_recv_msg_id(port, work, &parsed_msg, &parsed_id), QMP_IO_OK);
    CHECK_EQ_I64(test, parsed_msg.kind, QMP_MSG_RETURN);
    CHECK(test, parsed_id.present);
    CHECK_EQ_U64(test, parsed_id.value, 55u);

    port.context = too_big;
    work.line_cap = 8u;
    CHECK_EQ_I64(test, qmp_port_recv_msg_id(port, work, &parsed_msg, &parsed_id), QMP_IO_TOO_LONG);
    CHECK_EQ_I64(test, parsed_msg.kind, QMP_MSG_NONE);
    CHECK(test, !parsed_id.present);
    CHECK_EQ_I64(test, qmp_port_recv_msg_id(port, work, NULL, &parsed_id), QMP_IO_ARG);
}

CTEST_SUITE("qmp_cmd",
            {"qmp_cmd_capabilities_exact_bytes", t_qmp_cmd_capabilities_exact_bytes},
            {"qmp_cmd_abs_move_exact_bytes", t_qmp_cmd_abs_move_exact_bytes},
            {"qmp_cmd_button_exact_bytes", t_qmp_cmd_button_exact_bytes},
            {"qmp_cmd_key_exact_bytes", t_qmp_cmd_key_exact_bytes},
            {"qmp_cmd_ups_exact_bytes", t_qmp_cmd_ups_exact_bytes},
            {"qmp_cmd_screendump_exact_bytes", t_qmp_cmd_screendump_exact_bytes},
            {"qmp_cmd_overflow_and_null", t_qmp_cmd_overflow_and_null},
            {"qmp_parse_line_id_valid_and_nested", t_qmp_parse_line_id_valid_and_nested},
            {"qmp_parse_line_id_rejects_bad_ids", t_qmp_parse_line_id_rejects_bad_ids},
            {"qmp_port_recv_msg_id_round_trip", t_qmp_port_recv_msg_id_round_trip})
