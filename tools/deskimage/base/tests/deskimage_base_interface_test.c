#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/deskimage/base/deskimage_base.h"

static deskimage_error dibase_test_interface_error;

static int64_t dibase_test_interface_flag(bool value) {
    return value ? 1 : 0;
}

static void dibase_test_interface_accept(ctest_t *test, const char *text) {
    bool accepted = deskimage_interface_check(&dibase_test_interface_error, core_str_from_cstr(text));
    CHECK_EQ_I64(test, dibase_test_interface_flag(accepted), 1);
    CHECK_EQ_I64(test, dibase_test_interface_flag(dibase_test_interface_error.set), 0);
}

static void dibase_test_interface_refuse(ctest_t *test, const char *text) {
    bool accepted = deskimage_interface_check(&dibase_test_interface_error, core_str_from_cstr(text));
    CHECK_EQ_I64(test, dibase_test_interface_flag(accepted), 0);
    CHECK_EQ_I64(test, dibase_test_interface_flag(dibase_test_interface_error.set), 1);
    CHECK_EQ_I64(test, dibase_test_interface_flag(dibase_test_interface_error.text[0] != '\0'), 1);
}

static void dibase_test_interface_error_is(ctest_t *test, const char *text, const char *expected) {
    bool accepted = deskimage_interface_check(&dibase_test_interface_error, core_str_from_cstr(text));
    CHECK_EQ_I64(test, dibase_test_interface_flag(accepted), 0);
    CHECK_EQ_I64(test, dibase_test_interface_flag(dibase_test_interface_error.set), 1);
    CHECK_EQ_STR(test, dibase_test_interface_error.text, expected);
}

static void dibase_test_interface_length_and_character_edges(ctest_t *test) {
    static const char *const accepted[] = {
        "a", "deskguest0", "aaaaaaaaaaaaaaa", "desk_guest-9", "host0"
    };
    static const char *const refused[] = {
        "", "aaaaaaaaaaaaaaaa", "Deskguest0", "0guest", "-guest", "_guest", "desk.guest",
        "desk guest", "desk/guest", "desk;guest", "desk\n"
    };
    for (size_t index = 0; index < sizeof accepted / sizeof accepted[0]; index++) {
        dibase_test_interface_accept(test, accepted[index]);
    }
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        dibase_test_interface_refuse(test, refused[index]);
    }
    core_str_t missing = {NULL, 0};
    CHECK_EQ_I64(test, dibase_test_interface_flag(
                    deskimage_interface_check(&dibase_test_interface_error, missing)), 0);
}

static void dibase_test_interface_refusal_messages_and_null_error(ctest_t *test) {
    dibase_test_interface_error_is(test, "", "empty interface name");
    dibase_test_interface_error_is(test, "Bad0", "invalid interface name: 'Bad0'");
    dibase_test_interface_error_is(test, "aaaaaaaaaaaaaaaa",
                                   "invalid interface name: 'aaaaaaaaaaaaaaaa'");
    CHECK_EQ_I64(test, dibase_test_interface_flag(
                    deskimage_interface_check(NULL, core_str_from_cstr("deskguest0"))), 0);
}

CTEST_SUITE("deskimage_base_interface",
    {"length_and_character_edges", dibase_test_interface_length_and_character_edges},
    {"refusal_messages_and_null_error",
     dibase_test_interface_refusal_messages_and_null_error})
