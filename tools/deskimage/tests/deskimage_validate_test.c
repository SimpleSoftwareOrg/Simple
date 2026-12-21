#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskimage/deskimage.h"
#include "tools/deskimage/fixture_expected_two.h"
#include "tools/deskimage/fixture_site_a.h"
#include "tools/deskimage/fixture_site_b.h"
#include "tools/deskimage/tests/deskimage_assert.h"
#include "tools/deskimage/tests/deskimage_kit.h"

static char deskimage_validate_good4[130];
static char deskimage_validate_good128[130];
static char deskimage_validate_goodlabel63[130];
static char deskimage_validate_toolong[130];
static char deskimage_validate_badlabel[130];

static bool deskimage_validate_write_site_a(deskimage_test_state *state, char **path_out) {
    if (!deskimage_test_write_bytes(0u, "site_a.playbook", deskimage_fixture_site_a,
                                    deskimage_fixture_site_a_len)) {
        return false;
    }
    *path_out = deskimage_test_path(state, 0u, "site_a.playbook");
    return *path_out != NULL;
}

static bool deskimage_validate_write_fixtures(deskimage_test_state *state, char **path_a, char **path_b) {
    if (!deskimage_test_write_bytes(0u, "site_a.playbook", deskimage_fixture_site_a,
                                    deskimage_fixture_site_a_len) ||
        !deskimage_test_write_bytes(1u, "site_b.playbook", deskimage_fixture_site_b,
                                    deskimage_fixture_site_b_len)) {
        return false;
    }
    *path_a = deskimage_test_path(state, 0u, "site_a.playbook");
    *path_b = deskimage_test_path(state, 1u, "site_b.playbook");
    return *path_a != NULL && *path_b != NULL;
}

static void deskimage_validate_expect_bad_host(ctest_t *test, const char *hostname) {
    const char *hosts[1] = {hostname};
    deskimage_test_state *state = deskimage_test_state_get();
    CHECK(test, deskimage_test_make_playbook(state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES, hosts, 1u));
    CHECK(test, deskimage_test_write_bytes(2u, "bad-host.playbook", state->scratch_a,
                                           strlen(state->scratch_a)));
    char *path = deskimage_test_path(state, 2u, "bad-host.playbook");
    char *arguments[4] = {"deskimage", "--resolver", "192.0.2.1", path};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(4, arguments), 2);
    CHECK_EQ_STR(test, state->out_sink.data, "");
    CHECK(test, deskimage_assert_contains(state->err_sink.data, path));
    CHECK(test, deskimage_assert_contains(state->err_sink.data, ":2:"));
}

static void deskimage_validate_check_zero_hosts(ctest_t *test) {
    deskimage_test_state *state = deskimage_test_state_get();
    CHECK(test, deskimage_test_make_playbook(state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES, NULL, 0u));
    CHECK(test, deskimage_test_write_bytes(2u, "zero_hosts.playbook", state->scratch_a,
                                           strlen(state->scratch_a)));
    char *path = deskimage_test_path(state, 2u, "zero_hosts.playbook");
    char *arguments[4] = {"deskimage", "--resolver", "192.0.2.1", path};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(4, arguments), 2);
    CHECK_EQ_STR(test, state->out_sink.data, "");
    CHECK(test, deskimage_assert_contains(state->err_sink.data, "1..8 host records"));
}

static void deskimage_validate_check_eight_hosts(ctest_t *test) {
    static const char *const eight[8] = {
        "host-0.example", "host-1.example", "host-2.example", "host-3.example",
        "host-4.example", "host-5.example", "host-6.example", "host-7.example"
    };
    deskimage_assert_hosts expected = {eight, 8u};
    deskimage_test_state *state = deskimage_test_state_get();
    CHECK(test, deskimage_test_make_playbook(state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES, eight, 8u));
    CHECK(test, deskimage_test_write_bytes(2u, "eight.playbook", state->scratch_a, strlen(state->scratch_a)));
    char *path = deskimage_test_path(state, 2u, "eight.playbook");
    char *arguments[4] = {"deskimage", "--resolver", "192.0.2.1", path};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(4, arguments), 0);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    deskimage_test_slice nft;
    deskimage_test_slice dns;
    deskimage_test_slice counter;
    CHECK(test, deskimage_test_split_sections(state->out_sink.data, &nft, &dns, &counter));
    CHECK(test, deskimage_test_copy_slice(dns, state->scratch_b, DESKIMAGE_TEST_SCRATCH_BYTES));
    deskimage_assert_dnsmasq(test, state->scratch_b, &expected, "192.0.2.53");
}

static void deskimage_validate_check_nine_hosts(ctest_t *test) {
    static const char *const nine[9] = {
        "host-0.example", "host-1.example", "host-2.example", "host-3.example",
        "host-4.example", "host-5.example", "host-6.example", "host-7.example", "host-8.example"
    };
    deskimage_test_state *state = deskimage_test_state_get();
    CHECK(test, deskimage_test_make_playbook(state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES, nine, 9u));
    CHECK(test, deskimage_test_write_bytes(2u, "nine.playbook", state->scratch_a, strlen(state->scratch_a)));
    char *path = deskimage_test_path(state, 2u, "nine.playbook");
    char *arguments[4] = {"deskimage", "--resolver", "192.0.2.1", path};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(4, arguments), 2);
    CHECK_EQ_STR(test, state->out_sink.data, "");
    CHECK(test, deskimage_assert_contains(state->err_sink.data, "too many host records"));
}

static bool deskimage_validate_insert_late_host(const char *base, char *out, size_t capacity) {
    const char *found = strstr(base, "precond session_alive\n");
    if (found == NULL) {
        return false;
    }
    core_buf_t buffer;
    (void)core_buf_init(&buffer, out, capacity);
    core_buf_put(&buffer, base, (size_t)(found - base));
    core_buf_put_str(&buffer, core_str_from_cstr("precond session_alive\nhost late.example\n"));
    core_buf_put_str(&buffer, core_str_from_cstr(found + strlen("precond session_alive\n")));
    return !core_buf_overflow(&buffer);
}

static void deskimage_validate_check_misplaced_host(ctest_t *test) {
    static const char *const one[1] = {"site-a.example"};
    deskimage_test_state *state = deskimage_test_state_get();
    CHECK(test, deskimage_test_make_playbook(state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES, one, 1u));
    CHECK(test, deskimage_validate_insert_late_host(state->scratch_a, state->scratch_b,
                                                    DESKIMAGE_TEST_SCRATCH_BYTES));
    CHECK(test, deskimage_test_write_bytes(2u, "misplaced.playbook", state->scratch_b,
                                           strlen(state->scratch_b)));
    char *path = deskimage_test_path(state, 2u, "misplaced.playbook");
    char *arguments[4] = {"deskimage", "--resolver", "192.0.2.1", path};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(4, arguments), 2);
    CHECK_EQ_STR(test, state->out_sink.data, "");
    CHECK(test, deskimage_assert_contains(state->err_sink.data, path));
}

static void test_host_record_count_bounds_and_position(ctest_t *test) {
    deskimage_test_reset();
    deskimage_validate_check_zero_hosts(test);
    deskimage_validate_check_eight_hosts(test);
    deskimage_validate_check_nine_hosts(test);
    deskimage_validate_check_misplaced_host(test);
}

static void deskimage_validate_build_boundary_names(void) {
    memcpy(deskimage_validate_good4, "a.bc", 5u);
    memset(deskimage_validate_good128, 'a', 63u);
    deskimage_validate_good128[63] = '.';
    memset(deskimage_validate_good128 + 64, 'b', 56u);
    memcpy(deskimage_validate_good128 + 120, ".example", 8u);
    deskimage_validate_good128[128] = '\0';
    memset(deskimage_validate_goodlabel63, 'a', 63u);
    memcpy(deskimage_validate_goodlabel63 + 63, ".example", 8u);
    deskimage_validate_goodlabel63[71] = '\0';
    memset(deskimage_validate_toolong, 'a', 63u);
    deskimage_validate_toolong[63] = '.';
    memset(deskimage_validate_toolong + 64, 'b', 57u);
    memcpy(deskimage_validate_toolong + 121, ".example", 8u);
    deskimage_validate_toolong[129] = '\0';
    memset(deskimage_validate_badlabel, 'a', 64u);
    memcpy(deskimage_validate_badlabel + 64, ".example", 8u);
    deskimage_validate_badlabel[72] = '\0';
}

static bool deskimage_validate_server_line(deskimage_test_state *state, const char *hostname) {
    core_buf_t buffer;
    (void)core_buf_init(&buffer, state->scratch_b, DESKIMAGE_TEST_SCRATCH_BYTES);
    core_buf_put_str(&buffer, core_str_from_cstr("server=/"));
    core_buf_put_str(&buffer, core_str_from_cstr(hostname));
    core_buf_put_str(&buffer, core_str_from_cstr("/192.0.2.53"));
    return !core_buf_overflow(&buffer) &&
           deskimage_assert_contains(state->out_sink.data, state->scratch_b);
}

static void deskimage_validate_check_boundary_good(ctest_t *test) {
    const char *hosts[3] = {
        deskimage_validate_good4, deskimage_validate_good128, deskimage_validate_goodlabel63
    };
    deskimage_test_state *state = deskimage_test_state_get();
    CHECK(test, deskimage_test_make_playbook(state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES, hosts, 3u));
    CHECK(test, deskimage_test_write_bytes(2u, "bounds.playbook", state->scratch_a, strlen(state->scratch_a)));
    char *path = deskimage_test_path(state, 2u, "bounds.playbook");
    char *arguments[4] = {"deskimage", "--resolver", "192.0.2.1", path};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(4, arguments), 0);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    CHECK(test, deskimage_validate_server_line(state, deskimage_validate_good4));
    CHECK(test, deskimage_validate_server_line(state, deskimage_validate_good128));
    CHECK(test, deskimage_validate_server_line(state, deskimage_validate_goodlabel63));
}

static void test_hostname_length_and_label_boundaries(ctest_t *test) {
    deskimage_test_reset();
    deskimage_validate_build_boundary_names();
    deskimage_validate_check_boundary_good(test);
    deskimage_validate_expect_bad_host(test, "a.b");
    deskimage_validate_expect_bad_host(test, deskimage_validate_toolong);
    deskimage_validate_expect_bad_host(test, deskimage_validate_badlabel);
}

static void test_every_class_of_bad_hostname_is_refused(ctest_t *test) {
    static const char *const bad_names[] = {
        "", "localhost", "Site-A.example", "site_a.example", ".site-a.example",
        "site-a.example.", "site..example", "-site.example", "site-.example", "site.-example",
        "site.example-", "192.0.2.1", "127.0.0.1", "127.1", "0177.0.0.1", "0x7f.0.0.1",
        "0x7f.0x1", "2001:db8::1", "[2001:db8::1]", "::1", "*.site-a.example", "site-*.example",
        "https://site-a.example", "site-a.example:443", "site-a.example/path",
        "site-a.example evil.example", "site-a.example ", " site-a.example", "site-a.example'quote",
        "site-a.example\"quote", "site-a.example;drop", "site-a.example{bad}", "site-a.example\r",
        "site-a.example\tbad", "site-a.example#note"
    };
    deskimage_test_reset();
    for (size_t index = 0; index < sizeof bad_names / sizeof bad_names[0]; index++) {
        deskimage_validate_expect_bad_host(test, bad_names[index]);
    }
}

static void test_newline_injection_and_non_ascii_are_refused(ctest_t *test) {
    deskimage_test_state *state = deskimage_test_state_get();
    deskimage_test_reset();
    CHECK(test, !deskimage_validate_hostname(&state->work,
                                             core_str_from_cstr("site-a.example\nevil.example")));
    CHECK(test, state->work.error.set);
    CHECK(test, !deskimage_validate_hostname(&state->work, core_str_from_cstr("caf\xc3\xa9.example")));
    CHECK(test, state->work.error.set);
    const char *smuggled = "host site-a.example\nflush ruleset\n";
    CHECK(test, deskimage_test_write_bytes(2u, "smuggled.playbook", smuggled, strlen(smuggled)));
    char *path = deskimage_test_path(state, 2u, "smuggled.playbook");
    char *arguments[4] = {"deskimage", "--resolver", "192.0.2.1", path};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(4, arguments), 2);
    CHECK_EQ_STR(test, state->out_sink.data, "");
    CHECK(test, deskimage_assert_contains(state->err_sink.data, path));
}

static void test_bad_interface_names_are_refused(ctest_t *test) {
    static char *const bad_interfaces[] = {
        "", "aaaaaaaaaaaaaaaa", "Deskguest0", "0guest", "-guest", "desk.0", "desk 0",
        "desk\"0", "desk'0", "desk;0", "desk{0}", "desk\n0", "desk/0", "desk*"
    };
    deskimage_test_state *state = deskimage_test_state_get();
    char *path_a = NULL;
    deskimage_test_reset();
    CHECK(test, deskimage_validate_write_site_a(state, &path_a));
    for (size_t index = 0; index < sizeof bad_interfaces / sizeof bad_interfaces[0]; index++) {
        char *arguments[6] = {"deskimage", "--interface", bad_interfaces[index], "--resolver",
                              "192.0.2.1", path_a};
        deskimage_test_reset();
        CHECK_EQ_I64(test, deskimage_test_cli(6, arguments), 2);
        CHECK_EQ_STR(test, state->out_sink.data, "");
        CHECK(test, deskimage_assert_contains(state->err_sink.data, "interface"));
    }
    char *good_arguments[6] = {"deskimage", "--interface", "aaaaaaaaaaaaaaa", "--resolver",
                               "192.0.2.1", path_a};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(6, good_arguments), 0);
    CHECK(test, deskimage_assert_contains(state->out_sink.data,
                                          "iifname != \"aaaaaaaaaaaaaaa\" return"));
}

static void test_bad_resolver_and_upstream_addresses_are_refused(ctest_t *test) {
    static char *const bad_addresses[] = {
        "", "resolver.example", "192.0.2.1/24", "192.0.2.1:53", "fe80::1%deskguest0",
        "192.0.2.01", "0.0.0.0", "::", "224.0.0.1", "ff02::1", "255.255.255.255", "192.0.2.1 ",
        " 192.0.2.1", "192.0.2.1;drop", "192.0.2.1\"drop", "192.0.2.1{bad}", "192.0.2.1\n"
    };
    deskimage_test_state *state = deskimage_test_state_get();
    char *path_a = NULL;
    deskimage_test_reset();
    CHECK(test, deskimage_validate_write_site_a(state, &path_a));
    for (size_t index = 0; index < sizeof bad_addresses / sizeof bad_addresses[0]; index++) {
        char *resolver_arguments[4] = {"deskimage", "--resolver", bad_addresses[index], path_a};
        deskimage_test_reset();
        CHECK_EQ_I64(test, deskimage_test_cli(4, resolver_arguments), 2);
        CHECK_EQ_STR(test, state->out_sink.data, "");
        CHECK(test, deskimage_assert_contains(state->err_sink.data, "resolver"));
        char *upstream_arguments[6] = {"deskimage", "--resolver", "192.0.2.1", "--upstream",
                                       bad_addresses[index], path_a};
        deskimage_test_reset();
        CHECK_EQ_I64(test, deskimage_test_cli(6, upstream_arguments), 2);
        CHECK_EQ_STR(test, state->out_sink.data, "");
        CHECK(test, deskimage_assert_contains(state->err_sink.data, "upstream"));
    }
}

static void deskimage_validate_lowercase(deskimage_test_state *state) {
    size_t length = state->out_sink.length;
    for (size_t index = 0; index < length; index++) {
        char byte = state->out_sink.data[index];
        if (byte >= 'A' && byte <= 'Z') {
            byte = (char)(byte - 'A' + 'a');
        }
        state->scratch_b[index] = byte;
    }
    state->scratch_b[length] = '\0';
}

static void test_no_proxy_and_no_nat_rules_are_emitted(ctest_t *test) {
    static const char *const forbidden[] = {
        "proxy", "masquerade", "snat", "dnat", "redirect", "tproxy", "type nat"
    };
    deskimage_test_state *state = deskimage_test_state_get();
    char *path_a = NULL;
    char *arguments[4] = {"deskimage", "--resolver", "192.0.2.1", path_a};
    deskimage_test_reset();
    CHECK(test, deskimage_validate_write_site_a(state, &path_a));
    arguments[3] = path_a;
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(4, arguments), 0);
    deskimage_validate_lowercase(state);
    for (size_t index = 0; index < sizeof forbidden / sizeof forbidden[0]; index++) {
        CHECK(test, !deskimage_assert_contains(state->scratch_b, forbidden[index]));
    }
}

static void test_ipv6_resolver_and_upstream_emit_valid_ip6_rules(ctest_t *test) {
    static const char *const expected_hosts[] = {"media.site-a.example", "site-a.example"};
    deskimage_assert_hosts hosts = {expected_hosts, 2u};
    deskimage_test_state *state = deskimage_test_state_get();
    char *path_a = NULL;
    deskimage_test_reset();
    CHECK(test, deskimage_validate_write_site_a(state, &path_a));
    char *arguments[6] = {"deskimage", "--resolver", "2001:0db8::1", "--upstream", "2001:db8::53", path_a};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(6, arguments), 0);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    deskimage_test_slice nft;
    deskimage_test_slice dns;
    deskimage_test_slice counter;
    CHECK(test, deskimage_test_split_sections(state->out_sink.data, &nft, &dns, &counter));
    CHECK(test, deskimage_test_copy_slice(nft, state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES));
    CHECK(test, deskimage_test_copy_slice(dns, state->scratch_b, DESKIMAGE_TEST_SCRATCH_BYTES));
    deskimage_assert_nftables(test, state->scratch_a, "2001:db8::1");
    deskimage_assert_dnsmasq(test, state->scratch_b, &hosts, "2001:db8::53");
}

static void test_cli_runs_isolated_and_handles_missing_args_or_files(ctest_t *test) {
    deskimage_test_state *state = deskimage_test_state_get();
    char *path_a = NULL;
    char *path_b = NULL;
    deskimage_test_reset();
    CHECK(test, deskimage_validate_write_fixtures(state, &path_a, &path_b));
    char *arguments[9] = {
        "deskimage", "--interface", "deskguest0", "--resolver", "192.0.2.1", "--upstream",
        "192.0.2.53", path_a, path_b
    };
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(9, arguments), 0);
    CHECK_EQ_MEM(test, state->out_sink.data, state->out_sink.length, deskimage_fixture_expected_two,
                 deskimage_fixture_expected_two_len);
    char *missing_resolver[2] = {"deskimage", path_a};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(2, missing_resolver), 2);
    CHECK_EQ_STR(test, state->out_sink.data, "");
    char *absent_path = deskimage_test_path(state, 3u, "absent.playbook");
    char *missing_file[4] = {"deskimage", "--resolver", "192.0.2.1", absent_path};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(4, missing_file), 2);
    CHECK_EQ_STR(test, state->out_sink.data, "");
}

static bool deskimage_validate_limit_playbook(deskimage_test_state *state, uint32_t first_number) {
    const char *hosts[8];
    for (uint32_t index = 0; index < 8u; index++) {
        char *slot = state->scratch_b + index * 130u;
        core_buf_t buffer;
        (void)core_buf_init(&buffer, slot, 130u);
        core_buf_put_str(&buffer, core_str_from_cstr("host"));
        core_buf_put_u64(&buffer, first_number + index);
        core_buf_put_str(&buffer, core_str_from_cstr(".example"));
        if (core_buf_overflow(&buffer)) {
            return false;
        }
        hosts[index] = slot;
    }
    return deskimage_test_make_playbook(state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES, hosts, 8u);
}

static void test_total_host_limit_is_refused(ctest_t *test) {
    deskimage_test_state *state = deskimage_test_state_get();
    deskimage_test_reset();
    deskimage_work_reset(&state->work);
    uint32_t accepted = 0;
    uint32_t failed_book = 0;
    bool failed = false;
    for (uint32_t book = 0; book < 66u; book++) {
        CHECK(test, deskimage_validate_limit_playbook(state, book * 8u));
        deskimage_source source = {state->scratch_a, strlen(state->scratch_a), "limit.playbook"};
        if (deskimage_parse_playbook(&state->work, &source)) {
            accepted += 8u;
        } else {
            failed = true;
            failed_book = book;
            break;
        }
    }
    CHECK(test, failed);
    CHECK_EQ_U64(test, failed_book, 64);
    CHECK_EQ_U64(test, accepted, 512);
    CHECK_EQ_U64(test, state->work.hosts.count, 512);
    CHECK(test, deskimage_assert_contains(state->work.error.text, "max 512"));
}

static void test_cli_usage_errors_are_refused(ctest_t *test) {
    deskimage_test_state *state = deskimage_test_state_get();
    char *help_arguments[2] = {"deskimage", "--help"};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(2, help_arguments), 0);
    CHECK(test, deskimage_assert_contains(state->out_sink.data, "usage: deskimage"));
    CHECK_EQ_STR(test, state->err_sink.data, "");
    char *unknown_arguments[4] = {"deskimage", "--resolver", "192.0.2.1", "--bad"};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(4, unknown_arguments), 2);
    CHECK_EQ_STR(test, state->out_sink.data, "");
    CHECK(test, deskimage_assert_contains(state->err_sink.data, "unrecognized arguments"));
    char *missing_value[4] = {"deskimage", "--resolver", "192.0.2.1", "--interface"};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(4, missing_value), 2);
    CHECK_EQ_STR(test, state->out_sink.data, "");
    CHECK(test, deskimage_assert_contains(state->err_sink.data, "expected one argument"));
}

static void test_limits_and_defaults_are_pinned(ctest_t *test) {
    deskimage_test_state *state = deskimage_test_state_get();
    deskimage_test_reset();
    CHECK_EQ_U64(test, DESKIMAGE_MAX_PLAYBOOK_BYTES, 32768);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_LINE_BYTES, 160);
    CHECK_EQ_U64(test, DESKIMAGE_MIN_HOSTNAME_BYTES, 4);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_HOSTNAME_BYTES, 128);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_LABEL_BYTES, 63);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_HOSTS_PER_PLAYBOOK, 8);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_PRECONDS, 8);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_CONTROLS, 64);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_SCREENS, 64);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_CHECKS_PER_SCREEN, 3);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_STEPS, 64);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_READBACKS, 4);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_FIELD_CSV_ITEMS, 12);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_HOSTS, 512);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_PLAYBOOK_FILES, 128);
    CHECK_EQ_U64(test, DESKIMAGE_OUTPUT_BYTES, 524288);
    CHECK_EQ_U64(test, DESKIMAGE_ERROR_BYTES, 1024);
    CHECK_EQ_STR(test, state->work.options.interface_name, "deskguest0");
    CHECK_EQ_STR(test, state->work.options.upstream_text, "192.0.2.53");
    CHECK(test, state->work.options.resolver_text == NULL);
    CHECK_EQ_U64(test, state->work.options.playbook_count, 0);
}

CTEST_SUITE("deskimage_validate",
            {"test_host_record_count_bounds_and_position", test_host_record_count_bounds_and_position},
            {"test_hostname_length_and_label_boundaries", test_hostname_length_and_label_boundaries},
            {"test_every_class_of_bad_hostname_is_refused", test_every_class_of_bad_hostname_is_refused},
            {"test_newline_injection_and_non_ascii_are_refused",
             test_newline_injection_and_non_ascii_are_refused},
            {"test_bad_interface_names_are_refused", test_bad_interface_names_are_refused},
            {"test_bad_resolver_and_upstream_addresses_are_refused",
             test_bad_resolver_and_upstream_addresses_are_refused},
            {"test_no_proxy_and_no_nat_rules_are_emitted", test_no_proxy_and_no_nat_rules_are_emitted},
            {"test_ipv6_resolver_and_upstream_emit_valid_ip6_rules",
             test_ipv6_resolver_and_upstream_emit_valid_ip6_rules},
            {"test_cli_runs_isolated_and_handles_missing_args_or_files",
             test_cli_runs_isolated_and_handles_missing_args_or_files},
            {"test_total_host_limit_is_refused", test_total_host_limit_is_refused},
            {"test_cli_usage_errors_are_refused", test_cli_usage_errors_are_refused},
            {"test_limits_and_defaults_are_pinned", test_limits_and_defaults_are_pinned})
