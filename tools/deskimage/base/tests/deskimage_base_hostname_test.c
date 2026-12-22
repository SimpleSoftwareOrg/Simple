#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskimage/base/deskimage_base.h"

static deskimage_error dibase_test_hostname_error;
static char dibase_test_hostname_buffer[256];

static int64_t dibase_test_hostname_flag(bool value) {
    return value ? 1 : 0;
}

static void dibase_test_hostname_accept(ctest_t *test, core_str_t candidate) {
    deskimage_error_clear(&dibase_test_hostname_error);
    bool accepted = deskimage_hostname_check(&dibase_test_hostname_error, candidate, NULL, 0u);
    CHECK_EQ_I64(test, dibase_test_hostname_flag(accepted), 1);
    CHECK_EQ_I64(test, dibase_test_hostname_flag(dibase_test_hostname_error.set), 0);
}

static void dibase_test_hostname_refuse(ctest_t *test, core_str_t candidate) {
    deskimage_error_clear(&dibase_test_hostname_error);
    bool accepted = deskimage_hostname_check(&dibase_test_hostname_error, candidate, NULL, 0u);
    CHECK_EQ_I64(test, dibase_test_hostname_flag(accepted), 0);
    CHECK_EQ_I64(test, dibase_test_hostname_flag(dibase_test_hostname_error.set), 1);
    CHECK_EQ_I64(test, dibase_test_hostname_flag(dibase_test_hostname_error.text[0] != '\0'), 1);
}

static core_str_t dibase_test_hostname_labels(char *storage, size_t first_length, const char *suffix) {
    memset(storage, 'a', first_length);
    size_t suffix_length = strlen(suffix);
    memcpy(storage + first_length, suffix, suffix_length + 1u);
    return (core_str_t){storage, first_length + suffix_length};
}

static core_str_t dibase_test_hostname_long(char *storage, size_t middle, size_t last) {
    memset(storage, 'a', 63u);
    storage[63] = '.';
    memset(storage + 64u, 'b', middle);
    storage[64u + middle] = '.';
    memset(storage + 65u + middle, 'c', last);
    size_t total = 65u + middle + last;
    storage[total] = '\0';
    return (core_str_t){storage, total};
}

static void dibase_test_hostname_length_bounds_three_four_128_and_129(ctest_t *test) {
    dibase_test_hostname_refuse(test, core_str_from_cstr("a.b"));
    dibase_test_hostname_accept(test, core_str_from_cstr("a.bc"));
    dibase_test_hostname_accept(test, dibase_test_hostname_long(dibase_test_hostname_buffer, 56u, 7u));
    dibase_test_hostname_refuse(test, dibase_test_hostname_long(dibase_test_hostname_buffer, 56u, 8u));
}

static void dibase_test_hostname_label_bounds_63_and_64(ctest_t *test) {
    dibase_test_hostname_accept(test, dibase_test_hostname_labels(dibase_test_hostname_buffer, 63u,
                                                                   ".example"));
    dibase_test_hostname_refuse(test, dibase_test_hostname_labels(dibase_test_hostname_buffer, 64u,
                                                                  ".example"));
}

static void dibase_test_hostname_every_refused_form_is_refused(ctest_t *test) {
    static const char *const bad_forms[] = {
        "", "abc", "localhost", ".site.example", "site..example", "-site.example",
        "site-.example", "site_a.example", "*.site-a.example", "site-*.example",
        "https://site-a.example", "site-a.example:443", "site-a.example/path",
        "site-a.example evil.example", "site-a.example ", " site-a.example",
        "site-a.example\tbad", "192.0.2.1", "127.1", "0177.0.0.1", "0x7f.0.0.1",
        "0x7f.0x0.0x0.0x1", "2001:db8::1", "[2001:db8::1]", "caf\xc3\xa9.example",
        "site-a.example\n", "site-a.example\r"
    };
    for (size_t index = 0; index < sizeof bad_forms / sizeof bad_forms[0]; index++) {
        dibase_test_hostname_refuse(test, core_str_from_cstr(bad_forms[index]));
    }
}

static void dibase_test_hostname_uppercase_is_refused(ctest_t *test) {
    dibase_test_hostname_refuse(test, core_str_from_cstr("Site-A.example"));
    dibase_test_hostname_refuse(test, core_str_from_cstr("site-A.example"));
    dibase_test_hostname_refuse(test, core_str_from_cstr("site-a.Example"));
    dibase_test_hostname_refuse(test, core_str_from_cstr("SITE-A.EXAMPLE"));
}

static void dibase_test_hostname_trailing_dot_is_refused(ctest_t *test) {
    dibase_test_hostname_accept(test, core_str_from_cstr("site.example"));
    dibase_test_hostname_refuse(test, core_str_from_cstr("site.example."));
    dibase_test_hostname_refuse(test, core_str_from_cstr("a.bc."));
}

static void dibase_test_hostname_refusals_set_error_at_path_and_line(ctest_t *test) {
    deskimage_error_clear(&dibase_test_hostname_error);
    bool accepted = deskimage_hostname_check(&dibase_test_hostname_error,
                                             core_str_from_cstr("Site-A.example"),
                                             "fixture.playbook", 7u);
    CHECK_EQ_I64(test, dibase_test_hostname_flag(accepted), 0);
    CHECK_EQ_I64(test, dibase_test_hostname_flag(dibase_test_hostname_error.set), 1);
    CHECK_EQ_STR(test, dibase_test_hostname_error.text,
                 "fixture.playbook:7: invalid hostname label: 'Site-A.example'");
    accepted = deskimage_hostname_check(&dibase_test_hostname_error, core_str_from_cstr(""),
                                        "fixture.playbook", 9u);
    CHECK_EQ_I64(test, dibase_test_hostname_flag(accepted), 0);
    CHECK_EQ_STR(test, dibase_test_hostname_error.text, "fixture.playbook:9: empty hostname");
    accepted = deskimage_hostname_check(&dibase_test_hostname_error, core_str_from_cstr(""),
                                        NULL, 0u);
    CHECK_EQ_I64(test, dibase_test_hostname_flag(accepted), 0);
    CHECK_EQ_STR(test, dibase_test_hostname_error.text, "empty hostname");
    accepted = deskimage_hostname_check(&dibase_test_hostname_error,
                                        core_str_from_cstr("site-a.example\n"),
                                        "fixture.playbook", 3u);
    CHECK_EQ_I64(test, dibase_test_hostname_flag(accepted), 0);
    CHECK_EQ_STR(test, dibase_test_hostname_error.text,
                 "fixture.playbook:3: invalid characters in hostname: 'site-a.example\\n'");
}

CTEST_SUITE("deskimage_base_hostname",
    {"length_bounds_three_four_128_and_129",
     dibase_test_hostname_length_bounds_three_four_128_and_129},
    {"label_bounds_63_and_64", dibase_test_hostname_label_bounds_63_and_64},
    {"every_refused_form_is_refused", dibase_test_hostname_every_refused_form_is_refused},
    {"uppercase_is_refused", dibase_test_hostname_uppercase_is_refused},
    {"trailing_dot_is_refused", dibase_test_hostname_trailing_dot_is_refused},
    {"refusals_set_error_at_path_and_line",
     dibase_test_hostname_refusals_set_error_at_path_and_line})
