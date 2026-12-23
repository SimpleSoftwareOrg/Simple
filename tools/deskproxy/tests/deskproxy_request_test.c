#include "ctest/ctest.h"
#include "tools/deskproxy/deskproxy.h"

static deskproxy_request request_seen;

static bool request_take(const char *head) { return deskproxy_request_read(core_str_from_cstr(head), &request_seen); }

static bool request_host_is(const char *host) { return core_str_eq(request_seen.host, core_str_from_cstr(host)); }

static void request_connect(ctest_t *test) {
    CHECK(test, request_take("CONNECT shop.example:443 HTTP/1.1\r\nHost: other.example:443\r\n\r\n"));
    CHECK(test, request_host_is("shop.example"));
    CHECK_EQ_U64(test, request_seen.port, 443u);
    CHECK(test, !request_seen.plain);
}

static void request_plain(ctest_t *test) {
    CHECK(test, request_take("GET http://form.test.example/first?a=b:c HTTP/1.1\r\n\r\n"));
    CHECK(test, request_host_is("form.test.example"));
    CHECK_EQ_U64(test, request_seen.port, 80u);
    CHECK(test, request_seen.plain);
    CHECK(test, request_take("POST http://form.test.example:8080/ HTTP/1.1\r\n\r\n"));
    CHECK(test, request_host_is("form.test.example"));
    CHECK_EQ_U64(test, request_seen.port, 8080u);
}

static void request_port_range(ctest_t *test) {
    CHECK(test, request_take("CONNECT a.example:65535 HTTP/1.1\r\n\r\n"));
    CHECK_EQ_U64(test, request_seen.port, 65535u);
    CHECK(test, !request_take("CONNECT a.example:65536 HTTP/1.1\r\n\r\n"));
    CHECK(test, !request_take("CONNECT a.example:65979 HTTP/1.1\r\n\r\n"));
    CHECK(test, !request_take("CONNECT a.example:0 HTTP/1.1\r\n\r\n"));
    CHECK(test, !request_take("CONNECT a.example:0443 HTTP/1.1\r\n\r\n"));
    CHECK(test, !request_take("CONNECT a.example:+443 HTTP/1.1\r\n\r\n"));
    CHECK(test, !request_take("CONNECT a.example:443x HTTP/1.1\r\n\r\n"));
    CHECK(test, !request_take("CONNECT a.example: HTTP/1.1\r\n\r\n"));
    CHECK(test, !request_take("CONNECT a.example HTTP/1.1\r\n\r\n"));
}

static void request_bad_line(ctest_t *test) {
    static const char *const bad[] = {
        "", "\r\n\r\n", "CONNECT", "CONNECT a.example:443\r\n\r\n", "CONNECT a.example:443 HTTP/1.0\r\n\r\n",
        "CONNECT a.example:443 HTTP/1.1 \r\n\r\n", "CONNECT  a.example:443 HTTP/1.1\r\n\r\n",
        "connect a.example:443 HTTP/1.1\r\n\r\n", " CONNECT a.example:443 HTTP/1.1\r\n\r\n",
        "CONNECT a.example:443 HTTP/1.1\n\n", "GET / HTTP/1.1\r\n\r\n", "GET https://a.example/ HTTP/1.1\r\n\r\n",
        "GET http://a.example HTTP/1.1\r\n\r\n", "GET HTTP://a.example/ HTTP/1.1\r\n\r\n",
        "GET http://a.example:x/ HTTP/1.1\r\n\r\n", "GET http://a.example/\t HTTP/1.1\r\n\r\n",
        "ABCDEFGHIJKLMNOPQ http://a.example/ HTTP/1.1\r\n\r\n",
    };
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !request_take(bad[index]));
    }
}

static void request_user_part(ctest_t *test) {
    CHECK(test, request_take("GET http://shop.example@evil.example/ HTTP/1.1\r\n\r\n"));
    CHECK(test, request_host_is("shop.example@evil.example"));
    CHECK(test, !deskproxy_name_valid(request_seen.host));
    CHECK(test, request_take("CONNECT :443 HTTP/1.1\r\n\r\n"));
    CHECK(test, !deskproxy_name_valid(request_seen.host));
    CHECK(test, !request_take("CONNECT [::1]:443 HTTP/1.1\r\n\r\n"));
}

CTEST_SUITE("deskproxy_request", {"connect", request_connect}, {"plain", request_plain},
            {"port_range", request_port_range}, {"bad_line", request_bad_line}, {"user_part", request_user_part})
