#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/store_kit.h"

enum { HH_MAX_REQ = HTTPS_REQUEST_MAX };

typedef struct https_headers_call {
    outcall_request_headers fixed;
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t type;
    core_str_t auth;
    core_str_t capture;
    core_str_t body;
    core_str_t names[OUTCALL_HEADER_COUNT_MAX];
    core_str_t values[OUTCALL_HEADER_COUNT_MAX];
} https_headers_call;

static unsigned char https_headers_payload[HH_MAX_REQ];
static https_headers_call https_headers_request;
static fx_template https_headers_template;

static bool https_headers_open(void) {
    https_config config;
    https_fx_kinds[0].header_request_kind = FIRST_HEADER_REQUEST;
    https_fx_kinds[0].header_answered_kind = FIRST_HEADER_ANSWERED;
    config = https_fx_config();
    return https_init(&fx_driver, &config);
}

static bool https_headers_start(const char *credentials) { return fx_start_with(credentials) && https_headers_open(); }

static uint32_t https_headers_append(uint32_t offset, core_str_t part) {
    if (part.len > 0) memcpy(https_headers_payload + offset, part.ptr, part.len);
    return offset + (uint32_t)part.len;
}

static void https_headers_set_name_len(outcall_request_headers *fixed, uint32_t index, uint8_t length) {
    if (index == 0) fixed->header_name_bytes_1 = length;
    if (index == 1) fixed->header_name_bytes_2 = length;
    if (index == 2) fixed->header_name_bytes_3 = length;
    if (index == 3) fixed->header_name_bytes_4 = length;
}

static void https_headers_set_value_len(outcall_request_headers *fixed, uint32_t index, uint16_t length) {
    if (index == 0) fixed->header_value_bytes_1 = length;
    if (index == 1) fixed->header_value_bytes_2 = length;
    if (index == 2) fixed->header_value_bytes_3 = length;
    if (index == 3) fixed->header_value_bytes_4 = length;
}

static uint32_t https_headers_encode(void) {
    uint32_t offset = OUTCALL_REQUEST_HEADERS_BYTES;
    https_headers_request.fixed.starts = https_fx_starts();
    https_headers_request.fixed.method_bytes = (uint16_t)https_headers_request.method.len;
    https_headers_request.fixed.host_bytes = (uint16_t)https_headers_request.host.len;
    https_headers_request.fixed.path_bytes = (uint16_t)https_headers_request.path.len;
    https_headers_request.fixed.type_bytes = (uint16_t)https_headers_request.type.len;
    https_headers_request.fixed.auth_bytes = (uint16_t)https_headers_request.auth.len;
    https_headers_request.fixed.capture_bytes = (uint16_t)https_headers_request.capture.len;
    https_headers_request.fixed.body_bytes = (uint32_t)https_headers_request.body.len;
    for (uint32_t index = 0; index < OUTCALL_HEADER_COUNT_MAX; index++) {
        https_headers_set_name_len(&https_headers_request.fixed, index, (uint8_t)https_headers_request.names[index].len);
        https_headers_set_value_len(&https_headers_request.fixed, index, (uint16_t)https_headers_request.values[index].len);
    }
    memcpy(https_headers_payload, &https_headers_request.fixed, sizeof https_headers_request.fixed);
    offset = https_headers_append(offset, https_headers_request.method);
    offset = https_headers_append(offset, https_headers_request.host);
    offset = https_headers_append(offset, https_headers_request.path);
    offset = https_headers_append(offset, https_headers_request.type);
    offset = https_headers_append(offset, https_headers_request.auth);
    offset = https_headers_append(offset, https_headers_request.capture);
    offset = https_headers_append(offset, https_headers_request.body);
    for (uint32_t index = 0; index < OUTCALL_HEADER_COUNT_MAX; index++) {
        offset = https_headers_append(offset, https_headers_request.names[index]);
    }
    for (uint32_t index = 0; index < OUTCALL_HEADER_COUNT_MAX; index++) {
        offset = https_headers_append(offset, https_headers_request.values[index]);
    }
    return offset;
}

static void https_headers_get(uint64_t go_seq) {
    static fx_template path;
    memset(&https_headers_request, 0, sizeof https_headers_request);
    https_headers_request.fixed.go_seq = go_seq;
    https_headers_request.method = https_fx_text("GET");
    https_headers_request.host = https_fx_text("alpha.example");
    https_headers_request.path = fx_literal(&path, "/v1/items");
}

static void https_headers_add(uint32_t index, const char *name, core_str_t value, uint8_t secret) {
    https_headers_request.fixed.header_count = (uint8_t)(https_headers_request.fixed.header_count > index
                                                             ? https_headers_request.fixed.header_count
                                                             : index + 1u);
    https_headers_request.fixed.header_secret[index] = secret;
    https_headers_request.names[index] = https_fx_text(name);
    https_headers_request.values[index] = value;
}

static bool https_headers_serve(const char *body) {
    fx_script script = fx_ok(200, body);
    uint32_t length = https_headers_encode();
    fx_next = script;
    if (!fx_take_bytes(FIRST_HEADER_REQUEST, https_headers_payload, length, false)) return false;
    while (fx_driver.gap_turns > 0 && !fx_driver.indoors && !drv_inlet_holding(&fx_driver.inlet)) https_fx_turn();
    https_fx_turn();
    return https_fx_run();
}

static bool https_headers_refused_unsent(uint8_t outcome) {
    return fx_wire.exchanges == 0 && fx_answer_is(FIRST, outcome, 0) &&
           fx_books[FIRST].last.len == OUTCALL_ANSWERED_HEADERS_BYTES && fx_work_zero() && fx_index_zero();
}

static const char *const HTTPS_HEADERS_DENIED[14] = {
    "Host", "CONtent-Length", "Transfer-Encoding", "connection", "Authorization", "Cookie", "Proxy-Authorization",
    "UNDERSCORE_no", "TE", "Trailer", "Expect", "Content-Type", "Accept", "User-Agent"};

static void t_four_literal_headers_reach_the_wire_in_order(ctest_t *test) {
    static const char *const names[] = {"X-One", "X-Two", "X-Three", "X-Four"};
    static const char *const values[] = {"first value", "second", "", "four"};
    https_headers_get(1);
    CHECK(test, https_headers_start("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    for (uint32_t index = 0; index < 4; index++) https_headers_add(index, names[index], https_fx_text(values[index]), 0);
    CHECK(test, https_headers_serve("{}"));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, fx_wire.exchanges, 1);
    CHECK_EQ_U64(test, fx_wire.header_count, 4);
    for (uint32_t index = 0; index < 4; index++) {
        CHECK(test, core_str_eq(fx_wire.header_names[index], https_fx_text(names[index])));
        CHECK(test, core_str_eq(fx_wire.header_values[index], https_fx_text(values[index])));
    }
    CHECK(test, fx_work_zero() && fx_index_zero());
}

static void t_a_secret_header_expands_and_a_literal_marker_stays_literal(ctest_t *test) {
    https_headers_get(2);
    CHECK(test, https_headers_start("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    fx_template_begin(&https_headers_template);
    cred_put_literal(&https_headers_template.writer, https_fx_text("Token "));
    cred_put_name(&https_headers_template.writer, CRED_SECRET, https_fx_text("ALPHA_TOKEN"));
    https_headers_add(0, "X-Viber-Auth-Token", fx_template_end(&https_headers_template), 1);
    https_headers_add(1, "X-Literal", https_fx_text("{{ALPHA_TOKEN}}"), 0);
    CHECK(test, https_headers_serve("{}"));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK(test, core_str_eq(fx_wire.header_names[0], https_fx_text("X-Viber-Auth-Token")));
    CHECK(test, core_str_eq(fx_wire.header_values[0], https_fx_text("Token alpha-token-with-some-words")));
    CHECK(test, core_str_eq(fx_wire.header_values[1], https_fx_text("{{ALPHA_TOKEN}}")));
    CHECK(test, !fx_logged(https_fx_text("alpha-token-with-some-words")));
}

static void t_a_literal_header_carrying_a_secret_template_marker_is_refused(ctest_t *test) {
    core_str_t marker;
    https_headers_get(3);
    CHECK(test, https_headers_start("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    fx_template_begin(&https_headers_template);
    cred_put_name(&https_headers_template.writer, CRED_SECRET, https_fx_text("ALPHA_TOKEN"));
    marker = fx_template_end(&https_headers_template);
    https_headers_add(0, "X-Marker", marker, 0);
    fx_lines_begin();
    CHECK(test, https_headers_serve("{}"));
    CHECK(test, https_headers_refused_unsent(HTTPS_BAD_HEADER));
    CHECK(test, strstr(fx_lines_end(), "bad value") != NULL);
    CHECK_EQ_U64(test, fx_wire.exchanges, 0);
}

static void t_hostile_names_are_refused_before_send(ctest_t *test) {
    static const char *const names[] = {"X\rY", "X\nY", "X\r\nInjected: yes", "X:Y", "X Y", "", "Bad_Name", "Bad/Name"};
    static const char fortyone[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQ";
    CHECK(test, https_headers_start("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    for (uint32_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        https_headers_get(10 + index);
        https_headers_add(0, names[index], https_fx_text("value"), 0);
        CHECK(test, https_headers_serve("{}") && https_headers_refused_unsent(HTTPS_BAD_HEADER));
    }
    https_headers_get(30);
    https_headers_add(0, fortyone, https_fx_text("value"), 0);
    CHECK(test, https_headers_serve("{}") && https_headers_refused_unsent(HTTPS_BAD_HEADER));
}

static void t_every_denied_name_is_refused_in_mixed_case(ctest_t *test) {
    CHECK(test, https_headers_start("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    for (uint32_t index = 0; index < 14; index++) {
        const char *name = index == 7 ? "Te" : HTTPS_HEADERS_DENIED[index];
        https_headers_get(40 + index);
        https_headers_add(0, name, https_fx_text("value"), 0);
        CHECK(test, https_headers_serve("{}") && https_headers_refused_unsent(HTTPS_BAD_HEADER));
    }
}

static void t_hostile_values_are_refused_before_send(ctest_t *test) {
    static const char big_value[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                                    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    static const char *const values[] = {"a\rb", "a\nb", "a\r\nX-Injected: evil\r\n\r\n", "a\0b", "a\tb",
                                         "a\x7f", "a\x80", big_value};
    CHECK(test, https_headers_start("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    for (uint32_t index = 0; index < 7; index++) {
        if (index == 3) continue;
        https_headers_get(60 + index);
        https_headers_add(0, "X-Test", https_fx_text(values[index]), 0);
        CHECK(test, https_headers_serve("{}") && https_headers_refused_unsent(HTTPS_BAD_HEADER));
    }
    https_headers_get(70);
    https_headers_add(0, "X-Test", (core_str_t){values[3], 3}, 0);
    CHECK(test, https_headers_serve("{}") && https_headers_refused_unsent(HTTPS_BAD_HEADER));
    https_headers_get(71);
    https_headers_add(0, "X-Test", https_fx_text(big_value), 0);
    CHECK(test, https_headers_serve("{}") && https_headers_refused_unsent(HTTPS_BAD_HEADER));
}

static void t_duplicate_five_and_unused_slots_are_refused(ctest_t *test) {
    static const char *const names[] = {"X-A", "X-B", "X-C", "X-D", "X-E"};
    CHECK(test, https_headers_start("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    https_headers_get(80);
    https_headers_add(0, "X-One", https_fx_text("one"), 0);
    https_headers_add(1, "x-one", https_fx_text("two"), 0);
    CHECK(test, https_headers_serve("{}") && https_headers_refused_unsent(HTTPS_BAD_HEADER));
    https_headers_get(81);
    for (uint32_t index = 0; index < 4; index++) https_headers_add(index, names[index], https_fx_text("v"), 0);
    https_headers_request.fixed.header_count = 5;
    CHECK(test, https_headers_serve("{}") && https_headers_refused_unsent(HTTPS_BAD_HEADER));
    https_headers_get(82);
    https_headers_add(0, "X-One", https_fx_text("one"), 0);
    https_headers_request.names[1] = https_fx_text("X-Unused");
    CHECK(test, https_headers_serve("{}") && https_headers_refused_unsent(HTTPS_BAD_HEADER));
}

static void t_a_secret_with_a_control_byte_is_refused_without_leaking(ctest_t *test) {
    static const char control_secret[] = "bad\r\nX-Evil: 1";
    static const char long_secret[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                                      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    core_str_t secret = {control_secret, sizeof control_secret - 1u};
    const char *lines;
    CHECK(test, https_headers_start("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    CHECK_EQ_I64(test, secrets_take(&fx_secrets, https_fx_text("control_token"), https_fx_text("alpha.example"), secret), SECRETS_OK);
    https_headers_get(90);
    https_headers_add(0, "X-Secret", fx_taken(&https_headers_template, "control_token"), 1);
    fx_lines_begin();
    CHECK(test, https_headers_serve("{}") && https_headers_refused_unsent(HTTPS_BAD_HEADER));
    lines = fx_lines_end();
    CHECK(test, !fx_holds_run((const unsigned char *)lines, strlen(lines), secret));
    CHECK(test, !fx_logged(secret));
    CHECK_EQ_I64(test, secrets_take(&fx_secrets, https_fx_text("long_token"), https_fx_text("alpha.example"),
                                    (core_str_t){long_secret, sizeof long_secret - 1u}), SECRETS_OK);
    https_headers_get(91);
    https_headers_add(0, "X-Secret", fx_taken(&https_headers_template, "long_token"), 1);
    CHECK(test, https_headers_serve("{}") && https_headers_refused_unsent(HTTPS_BAD_HEADER));
}

static void t_missing_header_secret_is_no_secret_before_send(ctest_t *test) {
    CHECK(test, https_headers_start("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    https_headers_get(95);
    https_headers_add(0, "X-Secret", fx_secret(&https_headers_template, "MISSING_TOKEN"), 1);
    CHECK(test, https_headers_serve("{}") && https_headers_refused_unsent(HTTPS_NO_SECRET));
}

static void t_an_answer_echoing_a_header_secret_is_refused(ctest_t *test) {
    https_headers_get(100);
    CHECK(test, https_headers_start("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    https_headers_add(0, "X-Secret", fx_secret(&https_headers_template, "ALPHA_TOKEN"), 1);
    fx_lines_begin();
    CHECK(test, https_headers_serve("{\"echo\":\"alpha-token-with-some-words\"}"));
    CHECK(test, fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1));
    CHECK_EQ_U64(test, fx_wire.exchanges, 1);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->body_bytes, 0);
    CHECK_EQ_U64(test, fx_books[FIRST].last.len, OUTCALL_ANSWERED_HEADERS_BYTES);
    CHECK(test, !fx_logged(https_fx_text("alpha-token-with-some-words")));
    CHECK(test, strstr(fx_lines_end(), "alpha-token-with-some-words") == NULL);
}

static void t_an_encoded_header_secret_form_echo_is_refused(ctest_t *test) {
    https_headers_get(101);
    CHECK(test, https_headers_start("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    fx_template_begin(&https_headers_template);
    cred_open(&https_headers_template.writer, CRED_HEX_UPPER, 0);
    cred_put_name(&https_headers_template.writer, CRED_SECRET, https_fx_text("ALPHA_TOKEN"));
    cred_close(&https_headers_template.writer);
    https_headers_add(0, "X-Form", fx_template_end(&https_headers_template), 1);
    CHECK(test, https_headers_serve("{\"echo\":\"616C7068612D746F6B656E\"}"));
    CHECK(test, fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1));
    CHECK_EQ_U64(test, fx_wire.exchanges, 1);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->body_bytes, 0);
}

static bool https_headers_bad_rows(void) {
    https_config config;
    https_fx_kinds[0].header_request_kind = FIRST_HEADER_REQUEST;
    https_fx_kinds[0].header_answered_kind = 0;
    config = https_fx_config();
    if (https_init(&fx_driver, &config)) return false;
    https_fx_kinds[0].header_answered_kind = FIRST_HEADER_ANSWERED;
    https_fx_kinds[0].header_reserved = 1;
    if (https_init(&fx_driver, &config)) return false;
    https_fx_kinds[0].header_reserved = 0;
    https_fx_kinds[0].header_answered_kind = FIRST_ANSWERED;
    if (https_init(&fx_driver, &config)) return false;
    https_fx_kinds[0].header_answered_kind = FIRST_HEADER_ANSWERED;
    https_fx_kinds[0].header_request_kind = FIRST_HEADER_ANSWERED;
    if (https_init(&fx_driver, &config)) return false;
    https_fx_kinds[0].header_request_kind = FIRST_ANSWERED;
    return !https_init(&fx_driver, &config);
}

static void t_header_kinds_rows_are_checked(ctest_t *test) {
    https_config config;
    CHECK(test, https_fx_start());
    CHECK(test, https_headers_bad_rows());
    https_fx_kinds[0].header_request_kind = 0;
    https_fx_kinds[0].header_answered_kind = FIRST_HEADER_ANSWERED;
    config = https_fx_config();
    CHECK(test, !https_init(&fx_driver, &config));
}

static void t_a_header_request_shorter_than_the_fixed_part_is_dropped(ctest_t *test) {
    static const char *lines;
    https_config config;
    CHECK(test, fx_start_with("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    https_fx_kinds[0].header_request_kind = FIRST_HEADER_REQUEST;
    https_fx_kinds[0].header_answered_kind = FIRST_HEADER_ANSWERED;
    config = https_fx_config();
    CHECK(test, https_init(&fx_driver, &config));
    fx_lines_begin();
    CHECK(test, fx_take_bytes(FIRST_HEADER_REQUEST, https_headers_payload, OUTCALL_REQUEST_HEADERS_BYTES - 1u, false));
    lines = fx_lines_end();
    CHECK(test, strstr(lines, "it is not an outcall header request") != NULL);
    CHECK_EQ_U64(test, fx_driver.count, 0);
}

static const char HTTPS_HEADERS_KEY[] = "made-up-value-one-7391-abcdefgh";
static const keybook_rule HTTPS_HEADERS_RULES[] = {
    {.number = 1, .name = "MADE_ONE", .host_count = 1, .hosts = {"alpha.example"}, .form = KEYBOOK_FORM_LONG_KEY,
     .service = "One", .title = "Key", .hint = ""}};

static bool https_headers_store_start(void) {
    if (!https_kit_start(HTTPS_HEADERS_RULES, 1, "OTHER_LINE=nothing\n") || !https_headers_open()) return false;
    https_kit_made.entries[0] = (made_entry){.path = "made-one", .value = HTTPS_HEADERS_KEY, .version = 1, .there = true};
    https_headers_get(1);
    https_headers_add(0, "X-Key", fx_secret(&https_headers_template, "MADE_ONE"), 1);
    return true;
}

static bool https_headers_store_turn(const char *body, uint8_t outcome) {
    if (!https_headers_serve(body) || !fx_answer_is(FIRST, outcome, 1)) return false;
    return core_str_eq(fx_wire.header_values[0], https_fx_text(HTTPS_HEADERS_KEY)) && https_kit_nothing_held(HTTPS_HEADERS_KEY);
}

static void t_a_key_of_the_store_in_a_header_is_sent_and_wiped(ctest_t *test) {
    CHECK(test, https_headers_store_start());
    CHECK(test, https_headers_store_turn("{}", HTTPS_ANSWERED));
    CHECK(test, https_headers_store_turn("{\"part\":\"value-one-7391\"}", HTTPS_BAD_ANSWER));
    https_kit_made.sealed = true;
    fx_wire.exchanges = 0;
    CHECK(test, https_headers_serve("{}"));
    CHECK(test, https_headers_refused_unsent(HTTPS_KEY_LOCKED));
    https_fx_keystore = NULL;
}

CTEST_SUITE("https_headers",
    {"four_literal_headers_reach_the_wire_in_order", t_four_literal_headers_reach_the_wire_in_order},
    {"a_secret_header_expands_and_a_literal_marker_stays_literal",
     t_a_secret_header_expands_and_a_literal_marker_stays_literal},
    {"a_literal_header_carrying_a_secret_template_marker_is_refused",
     t_a_literal_header_carrying_a_secret_template_marker_is_refused},
    {"hostile_names_are_refused_before_send", t_hostile_names_are_refused_before_send},
    {"every_denied_name_is_refused_in_mixed_case", t_every_denied_name_is_refused_in_mixed_case},
    {"hostile_values_are_refused_before_send", t_hostile_values_are_refused_before_send},
    {"duplicate_five_and_unused_slots_are_refused", t_duplicate_five_and_unused_slots_are_refused},
    {"a_secret_with_a_control_byte_is_refused_without_leaking",
     t_a_secret_with_a_control_byte_is_refused_without_leaking},
    {"missing_header_secret_is_no_secret_before_send", t_missing_header_secret_is_no_secret_before_send},
    {"an_answer_echoing_a_header_secret_is_refused", t_an_answer_echoing_a_header_secret_is_refused},
    {"an_encoded_header_secret_form_echo_is_refused", t_an_encoded_header_secret_form_echo_is_refused},
    {"header_kinds_rows_are_checked", t_header_kinds_rows_are_checked},
    {"a_header_request_shorter_than_the_fixed_part_is_dropped",
     t_a_header_request_shorter_than_the_fixed_part_is_dropped},
            {"a_key_of_the_store_in_a_header_is_sent_and_wiped", t_a_key_of_the_store_in_a_header_is_sent_and_wiped})
