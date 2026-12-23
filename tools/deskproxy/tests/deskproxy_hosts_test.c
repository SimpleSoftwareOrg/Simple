#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskproxy/deskproxy.h"

static deskproxy_hosts hosts_table;
static char hosts_text[DESKPROXY_HOSTS_FILE_BYTES + 64];

static bool hosts_take(const char *text) { return deskproxy_hosts_read(&hosts_table, core_str_from_cstr(text)); }

static bool hosts_pass(const char *name) { return deskproxy_hosts_allow(&hosts_table, core_str_from_cstr(name)); }

static void hosts_exact_name(ctest_t *test) {
    CHECK(test, hosts_take("shop.example\nform.test.example\n"));
    CHECK_EQ_U64(test, hosts_table.count, 2u);
    CHECK(test, hosts_pass("shop.example"));
    CHECK(test, hosts_pass("form.test.example"));
    CHECK(test, !hosts_pass("a.shop.example"));
    CHECK(test, !hosts_pass("shop.example.evil.example"));
    CHECK(test, !hosts_pass("xshop.example"));
    CHECK(test, !hosts_pass("shop.exampl"));
    CHECK(test, !hosts_pass("example"));
}

static void hosts_names_below(ctest_t *test) {
    static const char *const outside[] = {
        "shop.example",       ".shop.example", "xshop.example", "evilshop.example", "a.evilshop.example",
        "a.shop.example.evil.example", "*.shop.example",
    };
    CHECK(test, hosts_take("*.shop.example"));
    CHECK(test, hosts_pass("a.shop.example"));
    CHECK(test, hosts_pass("a.b.c.shop.example"));
    for (size_t index = 0; index < sizeof outside / sizeof outside[0]; index++) {
        CHECK(test, !hosts_pass(outside[index]));
    }
}

static void hosts_unclean_name(ctest_t *test) {
    CHECK(test, hosts_take("shop.example\n*.shop.example\n"));
    CHECK(test, !hosts_pass("SHOP.example"));
    CHECK(test, !hosts_pass("shop.example."));
    CHECK(test, !hosts_pass("a..shop.example"));
    CHECK(test, !hosts_pass("a b.shop.example"));
    CHECK(test, !hosts_pass(""));
    CHECK(test, !deskproxy_hosts_allow(&hosts_table, (core_str_t){"a\0b.shop.example", 16u}));
}

static void hosts_bad_line(ctest_t *test) {
    static const char *const bad[] = {
        "",         "\n",           "shop.example\n\n", "shop.example\nSHOP.example\n", "shop.example\r\n",
        " shop.example", "shop.example ", "# note\nshop.example\n", "*.example\n", "*\n", "*.*.shop.example\n",
        "a.*.shop.example\n", "https://shop.example\n", "shop.example:443\n", "192.168.1.1\n", "[::1]\n", "localhost\n",
    };
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, hosts_take("shop.example\n"));
        CHECK(test, !hosts_take(bad[index]));
        CHECK_EQ_U64(test, hosts_table.count, 0u);
        CHECK(test, !hosts_pass("shop.example"));
    }
}

static size_t hosts_fill(uint32_t count) {
    size_t used = 0;
    for (uint32_t index = 0; index < count; index++) {
        memcpy(hosts_text + used, "shop.example\n", 13u);
        used += 13u;
    }
    return used;
}

static void hosts_line_limit(ctest_t *test) {
    CHECK(test, deskproxy_hosts_read(&hosts_table, (core_str_t){hosts_text, hosts_fill(256u)}));
    CHECK_EQ_U64(test, hosts_table.count, 256u);
    CHECK(test, !deskproxy_hosts_read(&hosts_table, (core_str_t){hosts_text, hosts_fill(257u)}));
    CHECK_EQ_U64(test, hosts_table.count, 0u);
}

static void hosts_long_name(char *out, size_t length) {
    for (size_t index = 0; index < length; index++) {
        out[index] = index % 32u == 31u ? '.' : 'a';
    }
    out[length - 1u] = 'b';
    out[length] = '\0';
}

static void hosts_name_length(ctest_t *test) {
    char name[160];
    hosts_long_name(name, 128u);
    CHECK(test, hosts_take(name));
    CHECK(test, hosts_pass(name));
    hosts_long_name(name, 129u);
    CHECK(test, !hosts_take(name));
    memcpy(name, "*.", 2u);
    hosts_long_name(name + 2, 128u);
    CHECK(test, hosts_take(name));
}

static void hosts_literal_address(ctest_t *test) {
    CHECK(test, !deskproxy_name_valid(core_str_from_cstr("127.0.0.1")));
    CHECK(test, !deskproxy_name_valid(core_str_from_cstr("[::1]")));
    CHECK(test, !deskproxy_name_valid(core_str_from_cstr("::1")));
    CHECK(test, deskproxy_name_valid(core_str_from_cstr("shop.example")));
}

CTEST_SUITE("deskproxy_hosts", {"exact_name", hosts_exact_name}, {"names_below", hosts_names_below},
            {"unclean_name", hosts_unclean_name}, {"bad_line", hosts_bad_line}, {"line_limit", hosts_line_limit},
            {"name_length", hosts_name_length}, {"literal_address", hosts_literal_address})
