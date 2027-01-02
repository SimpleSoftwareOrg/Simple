#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pressbody/pressbody.h"

static bool pressbody_test_parse(const char *text, pressbody *out) {
    const unsigned char *bytes = NULL;
    memcpy(&bytes, &text, sizeof bytes);
    return pressbody_parse(bytes, strlen(text), out);
}

static void pressbody_accepts_every_form(ctest_t *test) {
    static const uint8_t wanted[16] = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                                       0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff};
    static pressbody body;
    CHECK(test, pressbody_test_parse(
                    "{\"tap\":\"row_1.save\",\"thing\":\"Ab_9-:x.1\",\"seen\":\"Z0_a-:y.2\","
                    "\"number\":\"00112233445566778899aabbccddeeff\"}",
                    &body));
    CHECK_EQ_U64(test, body.form, PRESSBODY_TAP);
    CHECK_EQ_MEM(test, body.tap, body.tap_len, "row_1.save", 10);
    CHECK_EQ_MEM(test, body.thing, body.thing_len, "Ab_9-:x.1", 9);
    CHECK_EQ_MEM(test, body.seen, body.seen_len, "Z0_a-:y.2", 9);
    CHECK_EQ_MEM(test, body.number, sizeof body.number, wanted, sizeof wanted);
    CHECK(test, pressbody_test_parse("{\"yes\":\"00112233445566778899aabbccddeeff\"}", &body));
    CHECK_EQ_U64(test, body.form, PRESSBODY_YES);
    CHECK(test, pressbody_test_parse("{\"no\":\"00112233445566778899aabbccddeeff\"}", &body));
    CHECK_EQ_U64(test, body.form, PRESSBODY_NO);
    CHECK(test, pressbody_test_parse("{\"next\":\"00112233445566778899aabbccddeeff\"}", &body));
    CHECK_EQ_U64(test, body.form, PRESSBODY_NEXT);
}

static void pressbody_takes_a_mark_beside_every_form(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"tap\":\"a\",\"thing\":\"1\",\"seen\":\"1\",\"number\":\"00000000000000000000000000000001\",\"who\":\"0123456789abcdef\"}",
        "{\"who\":\"0123456789abcdef\",\"yes\":\"00000000000000000000000000000001\"}",
        "{\"no\":\"00000000000000000000000000000001\",\"who\":\"0123456789abcdef\"}",
        "{\"next\":\"00000000000000000000000000000001\",\"who\":\"0123456789abcdef\"}"};
    static const uint8_t wanted[PRESSBODY_WHO_BYTES] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef};
    static const uint8_t forms[] = {PRESSBODY_TAP, PRESSBODY_YES, PRESSBODY_NO, PRESSBODY_NEXT};
    static pressbody body;
    for (size_t index = 0; index < sizeof forms; index++) {
        CHECK(test, pressbody_test_parse(bodies[index], &body));
        CHECK_EQ_U64(test, body.form, forms[index]);
        CHECK_EQ_U64(test, body.has_who, 1);
        CHECK_EQ_MEM(test, body.who, sizeof body.who, wanted, sizeof wanted);
    }
    CHECK(test, pressbody_test_parse("{\"yes\":\"00000000000000000000000000000001\"}", &body));
    CHECK_EQ_U64(test, body.has_who, 0);
}

static void pressbody_accepts_any_order_and_whitespace(ctest_t *test) {
    static pressbody body;
    CHECK(test, pressbody_test_parse(
                    " \t\r\n { \"number\" : \"00000000000000000000000000000001\" , "
                    "\"seen\" : \"\" , \"thing\" : \"\" , \"tap\" : \"a\" } \n ",
                    &body));
    CHECK_EQ_U64(test, body.form, PRESSBODY_TAP);
    CHECK_EQ_U64(test, body.tap_len, 1);
    CHECK_EQ_U64(test, body.thing_len, 0);
    CHECK_EQ_U64(test, body.seen_len, 0);
    CHECK_EQ_U64(test, body.number[15], 1);
}

static const char *const PRESSBODY_BAD[] = {
    "",
    "   ",
    "{}",
    "{\"tap\":\"\",\"thing\":\"\",\"seen\":\"\",\"number\":\"00000000000000000000000000000001\"}",
    "{\"tap\":\"A\",\"thing\":\"\",\"seen\":\"\",\"number\":\"00000000000000000000000000000001\"}",
    "{\"tap\":\"a-b\",\"thing\":\"\",\"seen\":\"\",\"number\":\"00000000000000000000000000000001\"}",
    "{\"tap\":\"a:b\",\"thing\":\"\",\"seen\":\"\",\"number\":\"00000000000000000000000000000001\"}",
    "{\"tap\":\"a\",\"thing\":\"x y\",\"seen\":\"\",\"number\":\"00000000000000000000000000000001\"}",
    "{\"tap\":\"a\",\"thing\":\"\",\"seen\":\"x/y\",\"number\":\"00000000000000000000000000000001\"}",
    "{\"yes\":\"00000000000000000000000000000000\"}",
    "{\"yes\":\"0000000000000000000000000000001\"}",
    "{\"yes\":\"000000000000000000000000000000001\"}",
    "{\"yes\":\"0000000000000000000000000000000A\"}",
    "{\"yes\":\"0000000000000000000000000000000g\"}",
    "{\"yes\":\"0000000000000000000000000000000\\u0031\"}",
    "{\"\\u0079es\":\"00000000000000000000000000000001\"}",
    "{\"yes\":\"00000000000000000000000000000001\",\"yes\":\"00000000000000000000000000000002\"}",
    "{\"tap\":\"a\",\"tap\":\"b\",\"thing\":\"\",\"seen\":\"\",\"number\":\"00000000000000000000000000000001\"}",
    "{\"other\":\"00000000000000000000000000000001\"}",
    "{\"yes\":\"00000000000000000000000000000001\",\"extra\":\"x\"}",
    "{\"yes\":1}",
    "{\"yes\":null}",
    "{\"yes\":true}",
    "{\"yes\":{}}",
    "{\"yes\":[]}",
    "{\"yes\":\"00000000000000000000000000000001\",}",
    "{\"yes\":\"00000000000000000000000000000001\"}{}",
    "{\"yes\":\"00000000000000000000000000000001\"} x",
    "{\"tap\":\"a\",\"thing\":\"\",\"seen\":\"\"}",
    "{\"yes\":\"00000000000000000000000000000001\",\"no\":\"00000000000000000000000000000002\"}",
    "{\"yes\":\"00000000000000000000000000000001\",\"tap\":\"a\"}",
    "{\"who\":\"0123456789abcdef\"}",
    "{\"yes\":\"00000000000000000000000000000001\",\"who\":\"\"}",
    "{\"yes\":\"00000000000000000000000000000001\",\"who\":\"0123456789abcde\"}",
    "{\"yes\":\"00000000000000000000000000000001\",\"who\":\"0123456789abcdef0\"}",
    "{\"yes\":\"00000000000000000000000000000001\",\"who\":\"0123456789abcdeF\"}",
    "{\"yes\":\"00000000000000000000000000000001\",\"who\":\"0123456789abcdeg\"}",
    "{\"yes\":\"00000000000000000000000000000001\",\"who\":\"0123456789abcdef\",\"who\":\"0123456789abcdef\"}",
    "{\"yes\":\"00000000000000000000000000000001\",\"who\":\"0123456789abcdef\",\"other\":\"x\"}",
    "{\"who\":\"0123456789abcdef\",\"next\":1}"};

static void pressbody_fill_edge(char *buf) {
    static char tap[52];
    static char label[68];
    memset(tap, 'a', sizeof tap);
    memset(label, 'Z', sizeof label);
    memcpy(buf, "{\"tap\":\"", 8);
    memcpy(buf + 8, tap, 48);
    memcpy(buf + 56, "\",\"thing\":\"", 11);
    memcpy(buf + 67, label, 64);
    memcpy(buf + 131, "\",\"seen\":\"", 10);
    memcpy(buf + 141, label, 64);
    memcpy(buf + 205, "\",\"number\":\"00000000000000000000000000000001\"}", 47);
}

static void pressbody_tests_limits_at_the_edge(ctest_t *test) {
    static char buf[320];
    static pressbody body;
    pressbody_fill_edge(buf);
    CHECK(test, pressbody_test_parse(buf, &body));
    CHECK_EQ_U64(test, body.tap_len, 48);
    CHECK_EQ_U64(test, body.thing_len, 64);
    CHECK_EQ_U64(test, body.seen_len, 64);
    CHECK(test, !pressbody_test_parse(
                    "{\"tap\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
                    "\"thing\":\"\",\"seen\":\"\",\"number\":\"00000000000000000000000000000001\"}",
                    &body));
    CHECK(test, !pressbody_test_parse(
                    "{\"tap\":\"a\",\"thing\":\"ZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZ\","
                    "\"seen\":\"\",\"number\":\"00000000000000000000000000000001\"}",
                    &body));
    CHECK(test, !pressbody_test_parse(
                    "{\"tap\":\"a\",\"thing\":\"\",\"seen\":\"ZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZ\","
                    "\"number\":\"00000000000000000000000000000001\"}",
                    &body));
}

static void pressbody_refuses_bad_values_and_forms(ctest_t *test) {
    static const unsigned char empty_obj[2] = {'{', '}'};
    static pressbody body;
    for (size_t index = 0; index < sizeof PRESSBODY_BAD / sizeof PRESSBODY_BAD[0]; index++) {
        CHECK(test, !pressbody_test_parse(PRESSBODY_BAD[index], &body));
        CHECK_EQ_U64(test, body.form, PRESSBODY_NONE);
    }
    CHECK(test, !pressbody_parse(NULL, 0, &body));
    CHECK(test, !pressbody_parse(empty_obj, sizeof empty_obj, NULL));
}

static size_t pressbody_test_write(const pressbody *body, char *out, size_t cap) {
    static const char digits[] = "0123456789abcdef";
    static const char *const keys[] = {"yes", "no", "next"};
    char hex[PRESSBODY_NUMBER_HEX + 1];
    int32_t count;
    for (size_t index = 0; index < PRESSBODY_NUMBER_BYTES; index++) {
        hex[index * 2u] = digits[body->number[index] / 16u];
        hex[index * 2u + 1u] = digits[body->number[index] % 16u];
    }
    hex[PRESSBODY_NUMBER_HEX] = 0;
    if (body->form == PRESSBODY_TAP) {
        count = snprintf(out, cap, "{\"tap\":\"%.*s\",\"thing\":\"%.*s\",\"seen\":\"%.*s\",\"number\":\"%s\"}",
                         body->tap_len, body->tap, body->thing_len, body->thing, body->seen_len, body->seen, hex);
    } else {
        count = snprintf(out, cap, "{\"%s\":\"%s\"}", keys[body->form - PRESSBODY_YES], hex);
    }
    return count > 0 && (size_t)count < cap ? (size_t)count : 0;
}

static void pressbody_writes_back_to_same_struct(ctest_t *test) {
    static const char *const samples[] = {
        "{\"tap\":\"go.1\",\"thing\":\"T:1\",\"seen\":\"S-2\",\"number\":\"0123456789abcdef0123456789abcdef\"}",
        "{\"yes\":\"00000000000000000000000000000001\"}",
        "{\"no\":\"00000000000000000000000000000002\"}",
        "{\"next\":\"00000000000000000000000000000003\"}"};
    for (size_t index = 0; index < sizeof samples / sizeof samples[0]; index++) {
        static pressbody first;
        static pressbody second;
        static char written[320];
        size_t len;
        CHECK(test, pressbody_test_parse(samples[index], &first));
        len = pressbody_test_write(&first, written, sizeof written);
        CHECK_EQ_MEM(test, written, len, samples[index], strlen(samples[index]));
        CHECK(test, pressbody_test_parse(written, &second));
        CHECK_EQ_MEM(test, &first, sizeof first, &second, sizeof second);
    }
}

static void pressbody_takes_the_fields_of_a_form(ctest_t *test) {
    static const char fields[] = "{\"date\":\"2030-03-09\",\"note\":\"a } \\\" ] b\",\"paid\":[\"cash\"],\"bar\":1250}";
    static char text[1024];
    static pressbody body;
    int32_t count = snprintf(text, sizeof text, "{\"tap\":\"money.set\",\"fields\": %s ,\"number\":\"00112233445566778899aabbccddeeff\"}", fields);
    CHECK(test, count > 0 && pressbody_test_parse(text, &body));
    CHECK_EQ_U64(test, body.form, PRESSBODY_FILLED);
    CHECK_EQ_MEM(test, body.fields, body.fields_len, fields, sizeof fields - 1u);
    CHECK_EQ_MEM(test, body.tap, body.tap_len, "money.set", 9);
}

static void pressbody_refuses_fields_that_are_no_form(ctest_t *test) {
    static const char *const values[] = {"\"a\"", "[1]", "1", "{", "{\"a\":{\"b\":{\"c\":{\"d\":{}}}}}", "{\"a\":\"b}", "{\"a\":\"\n\"}", "{]", ""};
    static char text[2048];
    static pressbody body;
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        int32_t count = snprintf(text, sizeof text, "{\"tap\":\"a.b\",\"fields\":%s,\"number\":\"00112233445566778899aabbccddeeff\"}", values[index]);
        CHECK(test, count > 0 && !pressbody_test_parse(text, &body));
    }
    CHECK(test, !pressbody_test_parse("{\"tap\":\"a.b\",\"fields\":{},\"thing\":\"1\",\"seen\":\"\",\"number\":\"00112233445566778899aabbccddeeff\"}", &body));
    CHECK(test, !pressbody_test_parse("{\"tap\":\"a.b\",\"fields\":{}}", &body));
    CHECK(test, !pressbody_test_parse("{\"yes\":\"00112233445566778899aabbccddeeff\",\"fields\":{}}", &body));
}

static void pressbody_keeps_fields_to_their_limit(ctest_t *test) {
    static char value[PRESSBODY_FIELDS_MAX];
    static char text[PRESSBODY_FIELDS_MAX + 256];
    static pressbody body;
    memset(value, 'a', sizeof value - 1u);
    int32_t frame = snprintf(NULL, 0, "{\"a\":\"\"}");
    CHECK(test, frame > 0);
    int32_t most = PRESSBODY_FIELDS_MAX - frame;
    int32_t count = snprintf(text, sizeof text, "{\"tap\":\"a.b\",\"fields\":{\"a\":\"%.*s\"},\"number\":\"00112233445566778899aabbccddeeff\"}", most, value);
    CHECK(test, count > 0 && pressbody_test_parse(text, &body));
    CHECK_EQ_U64(test, body.fields_len, PRESSBODY_FIELDS_MAX);
    count = snprintf(text, sizeof text, "{\"tap\":\"a.b\",\"fields\":{\"a\":\"%.*sb\"},\"number\":\"00112233445566778899aabbccddeeff\"}", most, value);
    CHECK(test, count > 0 && !pressbody_test_parse(text, &body));
}

static bool pressbody_takes_beside(unsigned char code, bool escaped) {
    char text[128] = "{\"tap\":\"a.b\",\"fields\":{\"a\":\"x??\" ?},\"number\":\"00112233445566778899aabbccddeeff\"}";
    unsigned char bytes[sizeof text];
    static pressbody body;
    char *place = strstr(text, "??");
    size_t len = strlen(text);
    if (place == NULL) return false;
    memcpy(bytes, text, sizeof text);
    size_t at_string = (size_t)(place - text);
    bytes[at_string] = escaped ? '\\' : 'y';
    bytes[at_string + 1u] = escaped ? code : 'z';
    bytes[at_string + 4u] = escaped ? ' ' : code;
    return pressbody_parse(bytes, len, &body);
}

static void pressbody_refuses_control_signs_in_fields(ctest_t *test) {
    CHECK(test, pressbody_takes_beside('n', true));
    CHECK(test, !pressbody_takes_beside(0, true));
    CHECK(test, !pressbody_takes_beside('\n', true));
    CHECK(test, pressbody_takes_beside('\n', false));
    CHECK(test, !pressbody_takes_beside(0, false));
    CHECK(test, !pressbody_takes_beside(0x1f, false));
}

static void pressbody_takes_nested_row_list_fields(ctest_t *test) {
    static const char fields[] = "{\"month\":\"2027-06-01\",\"answers\":[{\"id\":1,\"label\":\"Bar\",\"unit\":\"people\",\"number\":[\"2\"],\"amount\":null}]}";
    static char text[512];
    static pressbody body;
    int32_t count = snprintf(text, sizeof text, "{\"tap\":\"money.answer_cost_gap\",\"fields\":%s,\"number\":\"00112233445566778899aabbccddeeff\"}", fields);
    CHECK(test, count > 0 && pressbody_test_parse(text, &body));
    CHECK_EQ_U64(test, body.form, PRESSBODY_FILLED);
    CHECK_EQ_MEM(test, body.fields, body.fields_len, fields, sizeof fields - 1u);
}

CTEST_SUITE("pressbody",
            {"refuses_control_signs_in_fields", pressbody_refuses_control_signs_in_fields},
            {"takes_the_fields_of_a_form", pressbody_takes_the_fields_of_a_form},
            {"takes_nested_row_list_fields", pressbody_takes_nested_row_list_fields},
            {"refuses_fields_that_are_no_form", pressbody_refuses_fields_that_are_no_form},
            {"keeps_fields_to_their_limit", pressbody_keeps_fields_to_their_limit},
            {"accepts_every_form", pressbody_accepts_every_form},
            {"accepts_any_order_and_whitespace", pressbody_accepts_any_order_and_whitespace},
            {"tests_limits_at_the_edge", pressbody_tests_limits_at_the_edge},
            {"refuses_bad_values_and_forms", pressbody_refuses_bad_values_and_forms},
            {"writes_back_to_same_struct", pressbody_writes_back_to_same_struct},
            {"takes_a_mark_beside_every_form", pressbody_takes_a_mark_beside_every_form})
