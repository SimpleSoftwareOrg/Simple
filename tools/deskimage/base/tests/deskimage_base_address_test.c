#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskimage/base/deskimage_base.h"

static deskimage_error dibase_test_address_error;
static deskimage_address dibase_test_address_output;

static int64_t dibase_test_address_flag(bool value) {
    return value ? 1 : 0;
}

static void dibase_test_address_accept(ctest_t *test, const char *text, const char *canonical,
                                       uint32_t version) {
    bool accepted = deskimage_address_parse(&dibase_test_address_error, "resolver",
                                            core_str_from_cstr(text),
                                            &dibase_test_address_output);
    CHECK_EQ_I64(test, dibase_test_address_flag(accepted), 1);
    CHECK_EQ_I64(test, dibase_test_address_flag(dibase_test_address_error.set), 0);
    CHECK_EQ_U64(test, dibase_test_address_output.version, version);
    CHECK_EQ_U64(test, dibase_test_address_output.text_len, strlen(canonical));
    CHECK_EQ_STR(test, dibase_test_address_output.text, canonical);
}

static void dibase_test_address_refuse(ctest_t *test, const char *text) {
    bool accepted = deskimage_address_parse(&dibase_test_address_error, "resolver",
                                            core_str_from_cstr(text),
                                            &dibase_test_address_output);
    CHECK_EQ_I64(test, dibase_test_address_flag(accepted), 0);
    CHECK_EQ_I64(test, dibase_test_address_flag(dibase_test_address_error.set), 1);
    CHECK_EQ_I64(test, dibase_test_address_flag(dibase_test_address_error.text[0] != '\0'), 1);
}

static void dibase_test_address_error_is(ctest_t *test, const char *role, const char *text,
                                         const char *expected) {
    deskimage_error_clear(&dibase_test_address_error);
    bool accepted = deskimage_address_parse(&dibase_test_address_error, role, core_str_from_cstr(text),
                                            &dibase_test_address_output);
    CHECK_EQ_I64(test, dibase_test_address_flag(accepted), 0);
    CHECK_EQ_I64(test, dibase_test_address_flag(dibase_test_address_error.set), 1);
    CHECK_EQ_STR(test, dibase_test_address_error.text, expected);
}

static void dibase_test_address_ipv4_edges_are_accepted_or_refused(ctest_t *test) {
    dibase_test_address_accept(test, "192.0.2.1", "192.0.2.1", 4u);
    dibase_test_address_accept(test, "0.0.0.1", "0.0.0.1", 4u);
    dibase_test_address_accept(test, "255.255.255.254", "255.255.255.254", 4u);
    dibase_test_address_accept(test, "223.255.255.255", "223.255.255.255", 4u);
    dibase_test_address_accept(test, "127.0.0.1", "127.0.0.1", 4u);
    dibase_test_address_refuse(test, "01.2.3.4");
    dibase_test_address_refuse(test, "192.0.2.01");
    dibase_test_address_refuse(test, "192.0.2.256");
    dibase_test_address_refuse(test, "192.0.2.1.5");
    dibase_test_address_refuse(test, "192.0.2");
    dibase_test_address_refuse(test, "192.0.2.1.");
    dibase_test_address_refuse(test, "192.0.2.");
    dibase_test_address_refuse(test, "1.2.3.4:53");
    dibase_test_address_refuse(test, "192.0.2.1/24");
}

static void dibase_test_address_ipv6_forms_are_accepted_or_refused(ctest_t *test) {
    dibase_test_address_accept(test, "2001:0db8:0000:0000:0000:0000:0000:0001", "2001:db8::1", 6u);
    dibase_test_address_accept(test, "::db8:1", "::db8:1", 6u);
    dibase_test_address_accept(test, "2001:db8::1", "2001:db8::1", 6u);
    dibase_test_address_accept(test, "2001:db8::", "2001:db8::", 6u);
    dibase_test_address_accept(test, "::ffff:192.0.2.1", "::ffff:c000:201", 6u);
    dibase_test_address_accept(test, "1:2:3:4:5:6:7:8", "1:2:3:4:5:6:7:8", 6u);
    dibase_test_address_accept(test, "2001:DB8::1", "2001:db8::1", 6u);
    dibase_test_address_refuse(test, "1:2:3:4:5:6:7:8:9");
    dibase_test_address_refuse(test, "2001::db8::1");
    dibase_test_address_refuse(test, "2001:db80a::1");
    dibase_test_address_refuse(test, "1:2:3:4:5:6:7");
    dibase_test_address_refuse(test, "2001:db8:::1");
    dibase_test_address_refuse(test, ":2001:db8::1");
    dibase_test_address_refuse(test, "2001:db8::1:");
    dibase_test_address_refuse(test, "::ffff:192.0.2.256");
    dibase_test_address_refuse(test, "::ffff:192.0.2.1:5");
    dibase_test_address_refuse(test, "1::2:3:4:5:6:7:8");
    dibase_test_address_refuse(test, "192.0.2.1::1");
}

static void dibase_test_address_ipv6_canonical_output_is_pinned_for_six_inputs(ctest_t *test) {
    dibase_test_address_accept(test, "2001:0db8:0000:0000:0000:0000:0000:0001", "2001:db8::1", 6u);
    dibase_test_address_accept(test, "2001:0db8:0001:0002:0003:0004:0005:0006",
                               "2001:db8:1:2:3:4:5:6", 6u);
    dibase_test_address_accept(test, "2001:0db8:0000:0000:0001:0000:0000:0001",
                               "2001:db8::1:0:0:1", 6u);
    dibase_test_address_accept(test, "2001:0db8:0000:0000:0001:0000:0000:0000",
                               "2001:db8:0:0:1::", 6u);
    dibase_test_address_accept(test, "0000:0000:0000:0000:0000:ffff:192.0.2.1",
                               "::ffff:c000:201", 6u);
    dibase_test_address_accept(test, "fe80:0000:0000:0000:0202:b3ff:fe1e:8329",
                               "fe80::202:b3ff:fe1e:8329", 6u);
}

static void dibase_test_address_unspecified_multicast_and_broadcast_are_refused(ctest_t *test) {
    dibase_test_address_refuse(test, "0.0.0.0");
    dibase_test_address_refuse(test, "224.0.0.1");
    dibase_test_address_refuse(test, "239.255.255.255");
    dibase_test_address_refuse(test, "255.255.255.255");
    dibase_test_address_refuse(test, "::");
    dibase_test_address_refuse(test, "0:0:0:0:0:0:0:0");
    dibase_test_address_refuse(test, "ff00::");
    dibase_test_address_refuse(test, "ff02::1");
    dibase_test_address_refuse(test, "ff05::1:3");
    dibase_test_address_accept(test, "127.0.0.1", "127.0.0.1", 4u);
    dibase_test_address_accept(test, "::1", "::1", 6u);
}

static void dibase_test_address_refusals_set_error_with_role_and_repr(ctest_t *test) {
    dibase_test_address_error_is(test, "resolver", "", "empty resolver address");
    dibase_test_address_error_is(test, "upstream", "resolver.example",
                                 "invalid upstream address: 'resolver.example'");
    dibase_test_address_error_is(test, "resolver", "0.0.0.0",
                                 "resolver address must be unicast: '0.0.0.0'");
    dibase_test_address_error_is(test, "upstream", "255.255.255.255",
                                 "upstream address must be unicast: '255.255.255.255'");
    dibase_test_address_error_is(test, "upstream", "1'2", "invalid upstream address: \"1'2\"");
}

static void dibase_test_address_null_arguments_are_refused(ctest_t *test) {
    core_str_t candidate = core_str_from_cstr("192.0.2.1");
    CHECK_EQ_I64(test, dibase_test_address_flag(deskimage_address_parse(
                        NULL, "resolver", candidate, &dibase_test_address_output)), 0);
    CHECK_EQ_I64(test, dibase_test_address_flag(deskimage_address_parse(
                        &dibase_test_address_error, NULL, candidate, &dibase_test_address_output)), 0);
    CHECK_EQ_I64(test, dibase_test_address_flag(deskimage_address_parse(
                        &dibase_test_address_error, "resolver", candidate, NULL)), 0);
    core_str_t missing = {NULL, 0};
    CHECK_EQ_I64(test, dibase_test_address_flag(deskimage_address_parse(
                        &dibase_test_address_error, "resolver", missing, &dibase_test_address_output)), 0);
    CHECK_EQ_I64(test, dibase_test_address_flag(dibase_test_address_error.set), 1);
}

CTEST_SUITE("deskimage_base_address",
    {"ipv4_edges_are_accepted_or_refused", dibase_test_address_ipv4_edges_are_accepted_or_refused},
    {"ipv6_forms_are_accepted_or_refused", dibase_test_address_ipv6_forms_are_accepted_or_refused},
    {"ipv6_canonical_output_is_pinned_for_six_inputs",
     dibase_test_address_ipv6_canonical_output_is_pinned_for_six_inputs},
    {"unspecified_multicast_and_broadcast_are_refused",
     dibase_test_address_unspecified_multicast_and_broadcast_are_refused},
    {"refusals_set_error_with_role_and_repr",
     dibase_test_address_refusals_set_error_with_role_and_repr},
    {"null_arguments_are_refused", dibase_test_address_null_arguments_are_refused})
