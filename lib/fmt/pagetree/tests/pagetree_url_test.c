#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pagetree/pagetree.h"

typedef struct pagetree_url_case {
    const char *url;
    const char *arg;
    bool expected;
} pagetree_url_case;

static pagetree_reader pagetree_url_reader;
static pagetree_doc pagetree_url_doc;
static char pagetree_url_host253[260];
static char pagetree_url_host254[260];
static char pagetree_url_buf253[280];
static char pagetree_url_buf254[280];

static core_str_t pagetree_url_str(const char *text) {
    return core_str_from_cstr(text);
}

static bool pagetree_check_host(const char *url, const char *host) {
    return pagetree_url_host_is(pagetree_url_str(url), pagetree_url_str(host));
}

static bool pagetree_check_path(const char *url, const char *prefix) {
    return pagetree_url_path_starts(pagetree_url_str(url), pagetree_url_str(prefix));
}

static void pagetree_url_run_host_cases(ctest_t *test, const pagetree_url_case *cases, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        CHECK_EQ_I64(test, pagetree_check_host(cases[index].url, cases[index].arg), cases[index].expected);
    }
}

static void pagetree_url_run_path_cases(ctest_t *test, const pagetree_url_case *cases, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        CHECK_EQ_I64(test, pagetree_check_path(cases[index].url, cases[index].arg), cases[index].expected);
    }
}

static void pagetree_test_https_and_http_test_example(ctest_t *test) {
    static const pagetree_url_case cases[13] = {
        {"https://form.example/new", "form.example", true},
        {"https://form.test.example/new", "form.test.example", true},
        {"http://form.test.example/new", "form.test.example", true},
        {"http://a.b.test.example/", "a.b.test.example", true},
        {"http://form.example/new", "form.example", false},
        {"http://test.example/new", "test.example", false},
        {"http://.test.example/new", ".test.example", false},
        {"http://notest.example/new", "notest.example", false},
        {"http://form.test.example.other/new", "form.test.example.other", false},
        {"https://sub.form.example/new", "form.example", false},
        {"ftp://form.test.example/new", "form.test.example", false},
        {"HTTPS://form.test.example/new", "form.test.example", false},
        {"HTTP://form.test.example/new", "form.test.example", false}
    };
    pagetree_url_run_host_cases(test, cases, 13u);
}

static void pagetree_test_hostile_urls_never_match(ctest_t *test) {
    static const pagetree_url_case cases[23] = {
        {"https://user@form.test.example/new", "form.test.example", false},
        {"https://user@form.test.example/new", "user@form.test.example", false},
        {"https://user:pass@form.test.example/new", "form.test.example", false},
        {"https://form.test.example:443/new", "form.test.example", false},
        {"https://form.test.example:443/new", "form.test.example:443", false},
        {"http://form.test.example:80/new", "form.test.example", false},
        {"https://form.test.example\\@evil.example/new", "form.test.example", false},
        {"https://form.test.example/a\\b", "form.test.example", false},
        {"https://form%2etest.example/new", "form.test.example", false},
        {"https://form.test.example/%2e%2e/admin", "form.test.example", false},
        {"https://form.test.example/%2fadmin", "form.test.example", false},
        {"https://form.test.example/%5cadmin", "form.test.example", false},
        {"https://form.test.example/%00", "form.test.example", false},
        {"https://FORM.test.example/new", "form.test.example", false},
        {"https://FORM.test.example/new", "FORM.test.example", false},
        {"https://form.test.example/new", "FORM.test.example", false},
        {"https://form.test.example./new", "form.test.example", false},
        {"https://form.test.example./new", "form.test.example.", false},
        {"https://1.2.3./", "1.2.3.", false},
        {"https://.form.test.example/new", "form.test.example", false},
        {"https://form..test.example/new", "form.test.example", false},
        {"https://form.test.example?x=1", "form.test.example", false},
        {"https://form.test.example#x", "form.test.example", false}
    };
    pagetree_url_run_host_cases(test, cases, 23u);
}

static void pagetree_test_path_starts_rules(ctest_t *test) {
    static const pagetree_url_case cases[19] = {
        {"https://form.example/new", "/new", true},
        {"https://form.example/new?a=1", "/new", true},
        {"https://form.example/new#top", "/new", true},
        {"http://form.test.example/new", "/new", true},
        {"http://form.example/new", "/new", false},
        {"https://FORM.example/new", "/new", false},
        {"https://form.example:443/new", "/new", false},
        {"https://user@form.example/new", "/new", false},
        {"https://form.example./new", "/new", false},
        {"https://form.example/old?next=/new", "/new", false},
        {"https://form.example/new/../old", "/new", false},
        {"https://form.example/new/./old", "/new", false},
        {"https://form.example/new/%2e", "/new", false},
        {"https://form.example/new/%2E", "/new", false},
        {"https://form.example/new/%2", "/new", false},
        {"https://form.example/new/%zz", "/new", false},
        {"https://form.example/new", "new", false},
        {"https://form.example", "/", false},
        {"https://form.example/new", "/new?a=1", false}
    };
    pagetree_url_run_path_cases(test, cases, 19u);
}

static void pagetree_test_path_exact_vs_prefix(ctest_t *test) {
    static const pagetree_url_case cases[7] = {
        {"https://form.example/new/edit", "/new", false},
        {"https://form.example/newsletter", "/new", false},
        {"https://form.example/new/confirm", "/new", false},
        {"https://form.example/new/", "/new", false},
        {"https://form.example/new/confirm", "/new/", true},
        {"https://form.example/new/", "/new/", true},
        {"https://form.example/new", "/new/", false}
    };
    pagetree_url_run_path_cases(test, cases, 7u);
}

static void pagetree_test_doc_url_methods(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_url_reader, &pagetree_url_doc, pagetree_url_str(
        "{\"page\":2,\"ask\":1,\"url\":\"https://form.test.example/new/item\",\"items\":0}\n{\"end\":0}\n")), 0);
    CHECK(test, pagetree_host_is(&pagetree_url_doc, pagetree_url_str("form.test.example")));
    CHECK(test, !pagetree_host_is(&pagetree_url_doc, pagetree_url_str("other.test.example")));
    CHECK(test, pagetree_path_starts(&pagetree_url_doc, pagetree_url_str("/new/")));
    CHECK(test, !pagetree_path_starts(&pagetree_url_doc, pagetree_url_str("/new")));
    CHECK(test, !pagetree_path_starts(&pagetree_url_doc, pagetree_url_str("/edit")));
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_url_reader, &pagetree_url_doc, pagetree_url_str(
        "{\"page\":2,\"ask\":1,\"url\":\"https://form.test.example\\\\@evil.example/new\",\"items\":0}\n{\"end\":0}\n")), 0);
    CHECK(test, !pagetree_host_is(&pagetree_url_doc, pagetree_url_str("form.test.example")));
    CHECK(test, !pagetree_path_starts(&pagetree_url_doc, pagetree_url_str("/")));
}

static void pagetree_url_build_host(char *host_out, char *url_out, size_t last_len) {
    size_t pos = 0u;
    for (size_t seg = 0u; seg < 3u; seg++) {
        memset(host_out + pos, 'a', 63u);
        pos += 63u;
        host_out[pos] = '.';
        pos++;
    }
    memset(host_out + pos, 'b', last_len);
    pos += last_len;
    host_out[pos] = '\0';
    memcpy(url_out, "https://", 8u);
    memcpy(url_out + 8u, host_out, pos);
    memcpy(url_out + 8u + pos, "/new", 5u);
}

static void pagetree_test_host_253_and_254_and_bad_pct(ctest_t *test) {
    pagetree_url_build_host(pagetree_url_host253, pagetree_url_buf253, 61u);
    pagetree_url_build_host(pagetree_url_host254, pagetree_url_buf254, 62u);
    CHECK_EQ_U64(test, strlen(pagetree_url_host253), 253u);
    CHECK_EQ_U64(test, strlen(pagetree_url_host254), 254u);
    const pagetree_url_case cases[6] = {
        {pagetree_url_buf253, pagetree_url_host253, true},
        {pagetree_url_buf254, pagetree_url_host254, false},
        {"https://form.test.example/%", "form.test.example", false},
        {"https://form.test.example/%2", "form.test.example", false},
        {"https://form.test.example/%zz", "form.test.example", false},
        {"https://form.test.example/%2g", "form.test.example", false}
    };
    pagetree_url_run_host_cases(test, cases, 6u);
}

static void pagetree_test_label_and_ipv4_limits(ctest_t *test) {
    char label63[64];
    char label64[65];
    char url63[80];
    char url64[80];
    memset(label63, 'a', 63u);
    label63[63] = '\0';
    memset(label64, 'a', 64u);
    label64[64] = '\0';
    memcpy(url63, "https://", 8u);
    memcpy(url63 + 8u, label63, 63u);
    memcpy(url63 + 71u, "/", 2u);
    memcpy(url64, "https://", 8u);
    memcpy(url64 + 8u, label64, 64u);
    memcpy(url64 + 72u, "/", 2u);
    const pagetree_url_case cases[6] = {
        {url63, label63, true},
        {url64, label64, false},
        {"https://01.2.3.4/", "01.2.3.4", false},
        {"https://1.2.3.256/", "1.2.3.256", false},
        {"https://0x7f.0.0.1/", "0x7f.0.0.1", false},
        {"https://192.0.2.1/", "192.0.2.1", true}
    };
    pagetree_url_run_host_cases(test, cases, 6u);
}

CTEST_SUITE("pagetree_url",
    {"https_and_http_test_example", pagetree_test_https_and_http_test_example},
    {"hostile_urls_never_match", pagetree_test_hostile_urls_never_match},
    {"path_starts_rules", pagetree_test_path_starts_rules},
    {"path_exact_vs_prefix", pagetree_test_path_exact_vs_prefix},
    {"doc_url_methods", pagetree_test_doc_url_methods},
    {"label_and_ipv4_limits", pagetree_test_label_and_ipv4_limits},
    {"host_253_and_254_and_bad_pct", pagetree_test_host_253_and_254_and_bad_pct})
