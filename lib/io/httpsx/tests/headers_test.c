#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/httpsx/tests/kit.h"
#include "tls_peer.h"

static const char HTTPSX_HDR_HOST[] = TLS_PEER_HOST;
static const char HTTPSX_HDR_AUTH[] = "Bearer kq7.secret-value_9";
static const char HTTPSX_HDR_BODY[] = "{\"pin\":\"4417\"}";
static char httpsx_hdr_answer_body[KIT_BODY_MAX];

static bool httpsx_hdr_ready(const char *answer)
{
    httpsx_kit_reset();
    kit_dns_cstr(HTTPSX_HDR_HOST, 1u);
    kit_answer_cstr(answer, KIT_END_HANG);
    return kit_init(kit_x());
}

static httpsx_request_t httpsx_hdr_post(void)
{
    httpsx_request_t request = kit_get(HTTPSX_HDR_HOST, "/v1/orders/17");
    request.method = core_str_from_cstr("POST");
    request.content_type = core_str_from_cstr("application/json");
    request.authorization = core_str_from_cstr(HTTPSX_HDR_AUTH);
    request.body = core_str_from_cstr(HTTPSX_HDR_BODY);
    return request;
}

static httpsx_extra_t httpsx_hdr_extra(const char *const *names, const char *const *values, uint8_t count)
{
    httpsx_extra_t extra;
    memset(&extra, 0, sizeof extra);
    extra.count = count;
    for (uint8_t index = 0; index < count && index < HTTPSX_HEADERS; index++) {
        extra.headers[index].name = core_str_from_cstr(names[index]);
        extra.headers[index].value = core_str_from_cstr(values[index]);
    }
    return extra;
}

static httpsx_rc_t httpsx_hdr_exchange(const httpsx_request_t *request, const httpsx_extra_t *extra,
                                       httpsx_response_t *response)
{
    httpsx_call_t call = {.request = request, .extra = extra, .deadline_ms = kit_now() + KIT_BUDGET,
                          .body = httpsx_hdr_answer_body, .cap = KIT_BODY_MAX, .response = response};
    return httpsx_exchange_headers(kit_x(), &call);
}

static bool httpsx_hdr_refused(const char *const *names, const char *const *values, uint8_t count)
{
    httpsx_request_t request = httpsx_hdr_post();
    httpsx_extra_t extra = httpsx_hdr_extra(names, values, count);
    httpsx_response_t response;
    size_t sent_len = 77;
    (void)kit_request(&sent_len);
    if (!httpsx_hdr_ready("HTTP/1.1 204 No Content\r\n\r\n")) return false;
    if (httpsx_hdr_exchange(&request, &extra, &response) != HTTPSX_E_REQUEST) return false;
    (void)kit_request(&sent_len);
    return kit_lookups() == 0 && sent_len == 0;
}

static void httpsx_hdr_check_sent(ctest_t *test, const char *want)
{
    size_t length = 0;
    const char *sent = kit_request(&length);
    CHECK_EQ_MEM(test, sent, length, want, strlen(want));
}

static void httpsx_headers_four_headers_are_written_and_sent(ctest_t *test)
{
    static const char *const names[] = {"X-One", "X-Two", "X-Three", "X-Four"};
    static const char *const values[] = {"first value", "second", "", "four"};
    static const char want[] = "POST /v1/orders/17 HTTP/1.1\r\nHost: tls.test.invalid\r\n"
        "Content-Type: application/json\r\nAuthorization: Bearer kq7.secret-value_9\r\nContent-Length: 14\r\n"
        "X-One: first value\r\nX-Two: second\r\nX-Three: \r\nX-Four: four\r\n"
        "Accept: application/json\r\nUser-Agent: simple-test/0.1\r\nConnection: close\r\n\r\n{\"pin\":\"4417\"}";
    httpsx_request_t request = httpsx_hdr_post();
    httpsx_extra_t extra = httpsx_hdr_extra(names, values, 4);
    httpsx_response_t response;
    CHECK(test, httpsx_hdr_ready("HTTP/1.1 201 Created\r\nContent-Length: 0\r\n\r\n"));
    CHECK_EQ_U64(test, httpsx_hdr_exchange(&request, &extra, &response), HTTPSX_OK);
    httpsx_hdr_check_sent(test, want);
}

static void httpsx_headers_empty_extra_matches_no_extra(ctest_t *test)
{
    static const char want[] = "POST /v1/orders/17 HTTP/1.1\r\nHost: tls.test.invalid\r\n"
        "Content-Type: application/json\r\nAuthorization: Bearer kq7.secret-value_9\r\nContent-Length: 14\r\n"
        "Accept: application/json\r\nUser-Agent: simple-test/0.1\r\nConnection: close\r\n\r\n{\"pin\":\"4417\"}";
    httpsx_request_t request = httpsx_hdr_post();
    httpsx_extra_t extra;
    httpsx_response_t response;
    memset(&extra, 0, sizeof extra);
    CHECK(test, httpsx_hdr_ready("HTTP/1.1 201 Created\r\nContent-Length: 0\r\n\r\n"));
    CHECK_EQ_U64(test, httpsx_hdr_exchange(&request, &extra, &response), HTTPSX_OK);
    httpsx_hdr_check_sent(test, want);
}

static void httpsx_headers_name_and_value_limits_are_exact(ctest_t *test)
{
    static char long_name[42];
    static char long_value[130];
    const char *names[1] = {long_name};
    const char *values[1] = {long_value};
    httpsx_request_t request = httpsx_hdr_post();
    httpsx_extra_t extra;
    httpsx_response_t response;
    memset(long_name, 'A', 40);
    long_name[40] = '\0';
    memset(long_value, 'v', 128);
    long_value[128] = '\0';
    extra = httpsx_hdr_extra(names, values, 1);
    CHECK(test, httpsx_hdr_ready("HTTP/1.1 204 No Content\r\n\r\n"));
    CHECK_EQ_U64(test, httpsx_hdr_exchange(&request, &extra, &response), HTTPSX_OK);
    long_value[128] = 'x';
    long_value[129] = '\0';
    CHECK(test, httpsx_hdr_refused(names, values, 1));
    long_value[128] = '\0';
    long_name[40] = 'A';
    long_name[41] = '\0';
    CHECK(test, httpsx_hdr_refused(names, values, 1));
    names[0] = "Bad_Name";
    CHECK(test, httpsx_hdr_refused(names, values, 1));
    names[0] = "Bad/Name";
    CHECK(test, httpsx_hdr_refused(names, values, 1));
}

static void httpsx_headers_every_denied_name_is_refused_in_any_case(ctest_t *test)
{
    static const char *const denied[] = {"Host", "CONTENT-LENGTH", "Transfer-Encoding", "connection",
        "Authorization", "Cookie", "proxy-authorization", "Upgrade", "TE", "Trailer", "Expect",
        "Content-Type", "Accept", "user-agent"};
    static const char *const values[] = {"x"};
    for (size_t index = 0; index < sizeof denied / sizeof denied[0]; index++) {
        const char *names[1] = {denied[index]};
        CHECK(test, httpsx_hdr_refused(names, values, 1));
    }
}

static void httpsx_headers_bad_names_and_duplicates_are_refused(ctest_t *test)
{
    static const char *const values[] = {"x", "y", "z"};
    const char *cases[][2] = {{"", "x"}, {"X:Y", "x"}, {"X Y", "x"}, {"X\r\nY", "x"}, {"X\nY", "x"}};
    static const char *const duplicate_names[] = {"X-One", "x-one"};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const char *names[1] = {cases[index][0]};
        const char *case_values[1] = {cases[index][1]};
        CHECK(test, httpsx_hdr_refused(names, case_values, 1));
    }
    CHECK(test, httpsx_hdr_refused(duplicate_names, values, 2));
}

static void httpsx_headers_hostile_values_are_refused_without_bytes(ctest_t *test)
{
    static const char *const names[] = {"X-Test"};
    const char *values[][1] = {{"a\r\nX-Injected: evil"}, {"a\rb"}, {"a\nb"}, {"a\0b"}, {"a\tb"},
                               {"a\x7f"}, {"a\x80"}, {"a\r\nX-Injected: evil\r\n\r\n"}};
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        const char *case_values[1] = {values[index][0]};
        if (index == 3) {
            httpsx_request_t request = httpsx_hdr_post();
            httpsx_extra_t extra;
            httpsx_response_t response;
            memset(&extra, 0, sizeof extra);
            extra.count = 1;
            extra.headers[0].name = core_str_from_cstr(names[0]);
            extra.headers[0].value = (core_str_t){"a\0b", 3};
            CHECK(test, httpsx_hdr_ready("HTTP/1.1 204 No Content\r\n\r\n"));
            CHECK_EQ_U64(test, httpsx_hdr_exchange(&request, &extra, &response), HTTPSX_E_REQUEST);
            CHECK_EQ_U64(test, kit_lookups(), 0);
            continue;
        }
        CHECK(test, httpsx_hdr_refused(names, case_values, 1));
    }
}

static void httpsx_headers_five_headers_are_refused(ctest_t *test)
{
    static const char *const names[] = {"X-A", "X-B", "X-C", "X-D", "X-E"};
    static const char *const values[] = {"1", "2", "3", "4", "5"};
    CHECK(test, httpsx_hdr_refused(names, values, 5));
}

static void httpsx_headers_public_builder_writes_checked_lines(ctest_t *test)
{
    static const char *names[] = {"MCP-Protocol-Version", "Mcp-Method"};
    static const char *const values[] = {"2026-07-28", "tools/call"};
    static char built_storage[1024];
    static const char want[] = "GET /v1/items?page=2 HTTP/1.1\r\nHost: tls.test.invalid\r\n"
        "MCP-Protocol-Version: 2026-07-28\r\nMcp-Method: tools/call\r\nAccept: application/json\r\n"
        "User-Agent: simple-test/0.1\r\nConnection: close\r\n\r\n";
    httpsx_request_t request = kit_get(HTTPSX_HDR_HOST, "/v1/items?page=2");
    httpsx_extra_t extra = httpsx_hdr_extra(names, values, 2);
    core_buf_t out;
    CHECK(test, core_buf_init(&out, built_storage, sizeof built_storage));
    CHECK(test, httpsx_request_build(&out, &request, &extra, core_str_from_cstr("simple-test/0.1")));
    CHECK(test, core_str_eq(core_buf_str(&out), core_str_from_cstr(want)));
    names[0] = "Host";
    extra = httpsx_hdr_extra(names, values, 2);
    CHECK(test, core_buf_init(&out, built_storage, sizeof built_storage));
    CHECK(test, !httpsx_request_build(&out, &request, &extra, core_str_from_cstr("simple-test/0.1")));
}

static void httpsx_headers_bad_slice_without_bytes_is_refused(ctest_t *test)
{
    httpsx_request_t request = httpsx_hdr_post();
    httpsx_extra_t extra;
    httpsx_response_t response;
    memset(&extra, 0, sizeof extra);
    extra.count = 1;
    extra.headers[0].name = (core_str_t){NULL, 1};
    extra.headers[0].value = core_str_from_cstr("x");
    CHECK(test, httpsx_hdr_ready("HTTP/1.1 204 No Content\r\n\r\n"));
    CHECK_EQ_U64(test, httpsx_hdr_exchange(&request, &extra, &response), HTTPSX_E_REQUEST);
    extra.headers[0].name = core_str_from_cstr("X-Test");
    extra.headers[0].value = (core_str_t){NULL, 1};
    CHECK_EQ_U64(test, httpsx_hdr_exchange(&request, &extra, &response), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(test, kit_lookups(), 0);
}

CTEST_SUITE("httpsx_headers",
    {"four_headers_are_written_and_sent", httpsx_headers_four_headers_are_written_and_sent},
    {"empty_extra_matches_no_extra", httpsx_headers_empty_extra_matches_no_extra},
    {"name_and_value_limits_are_exact", httpsx_headers_name_and_value_limits_are_exact},
    {"every_denied_name_is_refused_in_any_case", httpsx_headers_every_denied_name_is_refused_in_any_case},
    {"bad_names_and_duplicates_are_refused", httpsx_headers_bad_names_and_duplicates_are_refused},
    {"hostile_values_are_refused_without_bytes", httpsx_headers_hostile_values_are_refused_without_bytes},
    {"five_headers_are_refused", httpsx_headers_five_headers_are_refused},
    {"bad_slice_without_bytes_is_refused", httpsx_headers_bad_slice_without_bytes_is_refused},
    {"public_builder_writes_checked_lines", httpsx_headers_public_builder_writes_checked_lines})
