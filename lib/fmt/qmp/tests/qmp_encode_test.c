#include "ctest/ctest.h"
#include "lib/fmt/qmp/qmp.h"

static void test_pinned_limits(ctest_t *test) {
    CHECK_EQ_U64(test, QMP_CLASS_CAP, 64);
    CHECK_EQ_U64(test, QMP_DESC_CAP, 256);
    CHECK_EQ_U64(test, QMP_EVENT_CAP, 64);
    CHECK_EQ_U64(test, QMP_QCODE_MAX, 32);
    CHECK_EQ_U64(test, QMP_ABS_AXIS_MAX, 32767);
    CHECK_EQ_U64(test, QMP_MICROSEC_MAX, 999999);
    CHECK_EQ_U64(test, QMP_JSON_DEPTH, 16);
    CHECK_EQ_U64(test, QMP_SCRATCH_CAP, 512);
}

static void test_capabilities_line(ctest_t *test) {
    char room[128];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK_EQ_I64(test, qmp_encode_capabilities(&out), QMP_CODEC_OK);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "{\"execute\":\"qmp_capabilities\"}\n");
}

static void test_abs_pointer_move(ctest_t *test) {
    char room[256];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK_EQ_I64(test, qmp_encode_abs_move(&out, 1234, 32767), QMP_CODEC_OK);
    CHECK_EQ_STR(test, core_buf_cstr(&out),
                 "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
                 "{\"type\":\"abs\",\"data\":{\"axis\":\"x\",\"value\":1234}},"
                 "{\"type\":\"abs\",\"data\":{\"axis\":\"y\",\"value\":32767}}]}}\n");
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK_EQ_I64(test, qmp_encode_abs_move(&out, 32768, 0), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_abs_move(&out, 0, 32768), QMP_CODEC_ARG);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
}

static void test_button_press_and_release(ctest_t *test) {
    char room[256];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK_EQ_I64(test, qmp_encode_button(&out, QMP_BTN_LEFT, true), QMP_CODEC_OK);
    CHECK_EQ_STR(test, core_buf_cstr(&out),
                 "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
                 "{\"type\":\"btn\",\"data\":{\"button\":\"left\",\"down\":true}}]}}\n");
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK_EQ_I64(test, qmp_encode_button(&out, QMP_BTN_EXTRA, false), QMP_CODEC_OK);
    CHECK_EQ_STR(test, core_buf_cstr(&out),
                 "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
                 "{\"type\":\"btn\",\"data\":{\"button\":\"extra\",\"down\":false}}]}}\n");
    CHECK_EQ_I64(test, qmp_encode_button(&out, (qmp_button)99, true), QMP_CODEC_ARG);
}

static void test_all_button_names(ctest_t *test) {
    char room[256];
    core_buf_t out;
    const qmp_button btns[5] = {QMP_BTN_MIDDLE, QMP_BTN_RIGHT, QMP_BTN_WHEEL_UP, QMP_BTN_WHEEL_DOWN, QMP_BTN_SIDE};
    for (size_t idx = 0u; idx < 5u; idx++) {
        CHECK(test, core_buf_init(&out, room, sizeof room));
        CHECK_EQ_I64(test, qmp_encode_button(&out, btns[idx], true), QMP_CODEC_OK);
        CHECK(test, core_buf_len(&out) > 40u);
    }
}

static void test_key_press_and_release(ctest_t *test) {
    char room[256];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK_EQ_I64(test, qmp_encode_key(&out, core_str_from_cstr("shift_r"), true), QMP_CODEC_OK);
    CHECK_EQ_STR(test, core_buf_cstr(&out),
                 "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
                 "{\"type\":\"key\",\"data\":{\"key\":{\"type\":\"qcode\",\"data\":\"shift_r\"},\"down\":true}}]}}\n");
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK_EQ_I64(test, qmp_encode_key(&out, core_str_from_cstr("kp_0"), false), QMP_CODEC_OK);
    CHECK_EQ_STR(test, core_buf_cstr(&out),
                 "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
                 "{\"type\":\"key\",\"data\":{\"key\":{\"type\":\"qcode\",\"data\":\"kp_0\"},\"down\":false}}]}}\n");
}

static void test_many_ups_in_one_line(ctest_t *test) {
    static char room[512];
    core_buf_t out;
    core_str_t keys[] = {core_str_from_cstr("shift"), core_str_from_cstr("spc")};
    core_str_t bad[] = {core_str_from_cstr("shift"), core_str_from_cstr("a-b")};
    qmp_button button = QMP_BTN_LEFT;
    qmp_button wrong = (qmp_button)99;
    qmp_ups ups = {.keys = keys, .buttons = &button, .key_count = 2u, .button_count = 1u};
    qmp_ups bad_key = {.keys = bad, .buttons = &button, .key_count = 2u, .button_count = 1u};
    qmp_ups bad_button = {.keys = keys, .buttons = &wrong, .key_count = 2u, .button_count = 1u};
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK_EQ_I64(test, qmp_encode_ups(&out, &ups), QMP_CODEC_OK);
    CHECK_EQ_STR(test, core_buf_cstr(&out),
                 "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":["
                 "{\"type\":\"key\",\"data\":{\"key\":{\"type\":\"qcode\",\"data\":\"shift\"},\"down\":false}},"
                 "{\"type\":\"key\",\"data\":{\"key\":{\"type\":\"qcode\",\"data\":\"spc\"},\"down\":false}},"
                 "{\"type\":\"btn\",\"data\":{\"button\":\"left\",\"down\":false}}]}}\n");
    CHECK_EQ_I64(test, qmp_encode_ups(&out, &bad_key), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_ups(&out, &bad_button), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_ups(NULL, &ups), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_ups(&out, NULL), QMP_CODEC_ARG);
}

static void test_key_rejects_bad_qcode(ctest_t *test) {
    char room[256];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK_EQ_I64(test, qmp_encode_key(&out, core_str_from_cstr(""), true), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_key(&out, core_str_from_cstr("Ret"), true), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_key(&out, core_str_from_cstr("a-b"), true), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_key(&out, (core_str_t){NULL, 3}, true), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_key(&out, core_str_from_cstr("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"), true),
                 QMP_CODEC_ARG);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
}

static void test_screendump_png(ctest_t *test) {
    char room[256];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK_EQ_I64(test, qmp_encode_screendump(&out, core_str_from_cstr("/var/tmp/frame.png")), QMP_CODEC_OK);
    CHECK_EQ_STR(test, core_buf_cstr(&out),
                 "{\"execute\":\"screendump\",\"arguments\":{\"filename\":\"/var/tmp/frame.png\",\"format\":\"png\"}}\n");
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK_EQ_I64(test, qmp_encode_screendump(&out, core_str_from_cstr("a\"b\\c.png")), QMP_CODEC_OK);
    CHECK_EQ_STR(test, core_buf_cstr(&out),
                 "{\"execute\":\"screendump\",\"arguments\":{\"filename\":\"a\\\"b\\\\c.png\",\"format\":\"png\"}}\n");
}

static void test_screendump_rejects_bad_path_and_utf8(ctest_t *test) {
    char room[256];
    core_buf_t out;
    const char bad_utf8[2] = {(char)0xFF, 'x'};
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK_EQ_I64(test, qmp_encode_screendump(&out, core_str_from_cstr("")), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_screendump(&out, core_str_from_cstr("bad\npath")), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_screendump(&out, core_str_from_cstr("bad\rpath")), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_screendump(&out, (core_str_t){"a\0b", 3}), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_screendump(&out, (core_str_t){bad_utf8, 2}), QMP_CODEC_UTF8);
}

static void test_encode_null_and_overflow(ctest_t *test) {
    char tiny[12];
    core_buf_t out;
    CHECK_EQ_I64(test, qmp_encode_capabilities(NULL), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_abs_move(NULL, 0, 0), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_button(NULL, QMP_BTN_LEFT, true), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_key(NULL, core_str_from_cstr("ret"), true), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_encode_screendump(NULL, core_str_from_cstr("/a.png")), QMP_CODEC_ARG);
    CHECK(test, core_buf_init(&out, tiny, sizeof tiny));
    CHECK_EQ_I64(test, qmp_encode_capabilities(&out), QMP_CODEC_OVERFLOW);
    char exact[31];
    CHECK(test, core_buf_init(&out, exact, sizeof exact));
    CHECK_EQ_I64(test, qmp_encode_capabilities(&out), QMP_CODEC_OVERFLOW);
    char enough[32];
    CHECK(test, core_buf_init(&out, enough, sizeof enough));
    CHECK_EQ_I64(test, qmp_encode_capabilities(&out), QMP_CODEC_OK);
}

CTEST_SUITE("qmp_encode",
            {"pinned_limits", test_pinned_limits},
            {"capabilities_line", test_capabilities_line},
            {"abs_pointer_move", test_abs_pointer_move},
            {"button_press_and_release", test_button_press_and_release},
            {"all_button_names", test_all_button_names},
            {"key_press_and_release", test_key_press_and_release},
            {"many_ups_in_one_line", test_many_ups_in_one_line},
            {"key_rejects_bad_qcode", test_key_rejects_bad_qcode},
            {"screendump_png", test_screendump_png},
            {"screendump_rejects_bad_path_and_utf8", test_screendump_rejects_bad_path_and_utf8},
            {"encode_null_and_overflow", test_encode_null_and_overflow})
