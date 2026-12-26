#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/deskplan/address/deskaddress.h"

static void deskaddress_expect_host(ctest_t *test, const char *host, deskaddress_verdict want, size_t want_at) {
    size_t bad_at = 99;
    CHECK_EQ_U64(test, deskaddress_host_pattern(core_str_from_cstr(host), &bad_at), want);
    CHECK_EQ_U64(test, bad_at, want_at);
}

static void deskaddress_expect_path(ctest_t *test, const char *path, bool want, size_t want_at) {
    size_t bad_at = 99;
    CHECK_EQ_U64(test, deskaddress_path(core_str_from_cstr(path), &bad_at), want);
    if (!want) {
        CHECK_EQ_U64(test, bad_at, want_at);
    }
}

static void deskaddress_expect_match(ctest_t *test, const char *path, const char *pattern, bool want) {
    CHECK_EQ_U64(test, deskaddress_path_matches(core_str_from_cstr(path), core_str_from_cstr(pattern)), want);
}

static void deskaddress_test_hosts(ctest_t *test) {
    deskaddress_expect_host(test, "form.test.example", DESKADDRESS_GOOD, 0);
    deskaddress_expect_host(test, "a.bc", DESKADDRESS_GOOD, 0);
    deskaddress_expect_host(test, "a.b", DESKADDRESS_BAD_HOST, 0);
    deskaddress_expect_host(test, "abc.d", DESKADDRESS_BAD_HOST, 0);
    deskaddress_expect_host(test, "localhost", DESKADDRESS_BAD_HOST, 0);
    deskaddress_expect_host(test, "0x7f.0x1", DESKADDRESS_BAD_HOST, 0);
    deskaddress_expect_host(test, "form.Test.example", DESKADDRESS_BAD_HOST, 5);
    deskaddress_expect_host(test, "form..example", DESKADDRESS_BAD_HOST, 5);
    deskaddress_expect_host(test, "form.example.", DESKADDRESS_BAD_HOST, 13);
    deskaddress_expect_host(test, "-form.example", DESKADDRESS_BAD_HOST, 0);
    deskaddress_expect_host(test, "form-.example", DESKADDRESS_BAD_HOST, 0);
    deskaddress_expect_host(test, "form.example:443", DESKADDRESS_BAD_HOST, 5);
    size_t bad_at = 99;
    CHECK_EQ_U64(test, deskaddress_host((core_str_t){NULL, 0}, &bad_at), DESKADDRESS_BAD_HOST);
    CHECK_EQ_U64(test, deskaddress_host(core_str_from_cstr("*.form.example"), &bad_at), DESKADDRESS_BAD_HOST);
}

static void deskaddress_test_wildcards(ctest_t *test) {
    static const char *const public_ends[7] = {"*.co.uk", "*.com.au", "*.net.nz", "*.org.uk", "*.gov.uk", "*.edu.au", "*.ac.uk"};
    for (size_t idx = 0; idx < 7u; idx++) {
        deskaddress_expect_host(test, public_ends[idx], DESKADDRESS_BAD_WILDCARD, 0);
    }
    deskaddress_expect_host(test, "*.shop.co.uk", DESKADDRESS_GOOD, 0);
    deskaddress_expect_host(test, "*.media.example", DESKADDRESS_GOOD, 0);
    deskaddress_expect_host(test, "*.example", DESKADDRESS_BAD_WILDCARD, 0);
    deskaddress_expect_host(test, "*.", DESKADDRESS_BAD_WILDCARD, 2);
    deskaddress_expect_host(test, "*.*.example", DESKADDRESS_BAD_HOST, 2);
    deskaddress_expect_host(test, "*.media.12", DESKADDRESS_BAD_HOST, 0);
    deskaddress_expect_host(test, "*.co.12", DESKADDRESS_BAD_HOST, 0);
    CHECK(test, deskaddress_is_wildcard(core_str_from_cstr("*.media.example")));
    CHECK(test, !deskaddress_is_wildcard(core_str_from_cstr("media.example")));
}

static void deskaddress_test_host_lengths(ctest_t *test) {
    char host[130];
    size_t bad_at = 0;
    memset(host, 'a', sizeof host);
    host[63] = '.';
    host[120] = '.';
    CHECK_EQ_U64(test, deskaddress_host((core_str_t){host, 128}, &bad_at), DESKADDRESS_GOOD);
    CHECK_EQ_U64(test, deskaddress_host((core_str_t){host, 129}, &bad_at), DESKADDRESS_BAD_HOST);
    CHECK_EQ_U64(test, deskaddress_host((core_str_t){host, 67}, &bad_at), DESKADDRESS_GOOD);
    host[63] = 'a';
    host[64] = '.';
    CHECK_EQ_U64(test, deskaddress_host((core_str_t){host, 68}, &bad_at), DESKADDRESS_BAD_HOST);
}

static void deskaddress_test_test_hosts(ctest_t *test) {
    static const char *const good[] = {"form.test.example", "*.test.example", "*.media.test.example"};
    static const char *const bad[] = {".test.example", "test.example", "form.not-test.example", "xtest.example", "a.test.example.other.example",
                                      "form.test.example.", "form.TEST.example", "*.not-test.example", ""};
    for (size_t idx = 0; idx < sizeof good / sizeof good[0]; idx++) {
        CHECK(test, deskaddress_is_test_host(core_str_from_cstr(good[idx])));
    }
    for (size_t idx = 0; idx < sizeof bad / sizeof bad[0]; idx++) {
        CHECK(test, !deskaddress_is_test_host(core_str_from_cstr(bad[idx])));
    }
}

static void deskaddress_test_paths(ctest_t *test) {
    deskaddress_expect_path(test, "/new", true, 0);
    deskaddress_expect_path(test, "/v1.2/item_~-a/Z/", true, 0);
    deskaddress_expect_path(test, "/", false, 0);
    deskaddress_expect_path(test, "", false, 0);
    deskaddress_expect_path(test, "new", false, 0);
    deskaddress_expect_path(test, "//new", false, 1);
    deskaddress_expect_path(test, "/new//b", false, 5);
    deskaddress_expect_path(test, "/./b", false, 1);
    deskaddress_expect_path(test, "/a/..", false, 3);
    deskaddress_expect_path(test, "/a/../b", false, 3);
    deskaddress_expect_path(test, "/a?b", false, 2);
    deskaddress_expect_path(test, "/a#b", false, 2);
    deskaddress_expect_path(test, "/a%2fb", false, 2);
    deskaddress_expect_path(test, "/a\\b", false, 2);
    deskaddress_expect_path(test, "/.../b", true, 0);
}

static void deskaddress_test_path_matches(ctest_t *test) {
    deskaddress_expect_match(test, "/new", "/new", true);
    deskaddress_expect_match(test, "/newsletter", "/new", false);
    deskaddress_expect_match(test, "/new/confirm", "/new", false);
    deskaddress_expect_match(test, "/event/1", "/event/", true);
    deskaddress_expect_match(test, "/event/", "/event/", true);
    deskaddress_expect_match(test, "/event", "/event/", false);
    deskaddress_expect_match(test, "/events/1", "/event/", false);
}

CTEST_SUITE("deskaddress",
            {"hosts", deskaddress_test_hosts},
            {"wildcards", deskaddress_test_wildcards},
            {"host_lengths", deskaddress_test_host_lengths},
            {"test_hosts", deskaddress_test_test_hosts},
            {"paths", deskaddress_test_paths},
            {"path_matches", deskaddress_test_path_matches})
