#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/nameno/nameno.h"
#include "systems/factory_faults/fault/catalog/fault_sound.h"
#include "systems/factory_faults/fault/catalog/tests/fault_kit.h"

enum { ROOM = 300 };

typedef struct fault_number {
    const char *name;
    uint64_t number;
} fault_number;

static char name_room[ROOM];

static core_str_t row_of(char letter, size_t length) {
    memset(name_room, letter, sizeof name_room);
    return (core_str_t){name_room, length};
}

static bool names_kind(const char *name) {
    uint64_t kind = 0;
    bool taken = fault_kind_number(core_str_from_cstr(name), &kind);
    return taken && kind != 0;
}

static bool names_check(const char *name) {
    uint64_t check = 0;
    bool taken = fault_check_number(core_str_from_cstr(name), &check);
    return taken && check != 0;
}

static void t_a_name_has_the_number_of_the_book_of_checks(ctest_t *test) {
    static const fault_number checks[] = {
        {"shop:lib/ds/box:box_test", 8451811066968854835U},
        {"shop:lib/fmt/line:line_fuzz", 6500430647453627376U},
        {"shop:check:structure", 17783796867917661120U},
    };
    for (size_t index = 0; index < sizeof checks / sizeof checks[0]; index++) {
        uint64_t check = 0;
        uint64_t kind = 0;
        CHECK(test, fault_check_number(core_str_from_cstr(checks[index].name), &check));
        CHECK_EQ_U64(test, check, checks[index].number);
        CHECK(test, nameno_cause(core_str_from_cstr(checks[index].name), &kind));
        CHECK_EQ_U64(test, kind, checks[index].number);
    }
}

static void t_a_kind_has_the_number_of_its_name(ctest_t *test) {
    static const fault_number kinds[] = {
        {"a list is full", 6361939285105578764U},
        {"time compared across clocks", 17870856355341517762U},
        {"a-b 7", 5270886793083234380U},
    };
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        uint64_t kind = 0;
        CHECK(test, fault_kind_number(core_str_from_cstr(kinds[index].name), &kind));
        CHECK_EQ_U64(test, kind, kinds[index].number);
    }
}

static void t_a_check_of_0_is_refused(ctest_t *test) {
    static const fault_kit_change change = {FAULT_KIT_ANSWERED, "check=0"};
    CHECK(test, !nameno_is_check(0));
    CHECK(test, nameno_is_check(1));
    CHECK_EQ_STR(test, fault_kit_wrong(&change, false), "");
}

static void t_a_kind_of_0_becomes_1(ctest_t *test) {
    static const fault_kit_change change = {FAULT_KIT_KINDED, "kind=0"};
    CHECK_EQ_U64(test, nameno_as_cause(0), 1);
    CHECK_EQ_U64(test, nameno_as_cause(2), 2);
    CHECK_EQ_STR(test, fault_kit_wrong(&change, false), "");
}

static void t_a_kind_is_named_with_small_letters_digits_blanks_and_dashes(ctest_t *test) {
    static const char *const wrong[] = {"", " ", " a", "a ", "a  b", "A list", "a_b", "a\tb", "a\nb", "a.b", "a/b", "a:b", "a`b", "a{b", "caf\xC3\xA9"};
    static const char *const right[] = {"a", "0", "9", "z", "-", "a b", "a-b 0 9 z"};
    uint64_t kind = 0;
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK(test, !names_kind(wrong[index]));
    for (size_t index = 0; index < sizeof right / sizeof right[0]; index++) CHECK(test, names_kind(right[index]));
    CHECK(test, fault_kind_number(row_of('a', FAULT_NAME_MOST), &kind));
    CHECK(test, !fault_kind_number(row_of('a', FAULT_NAME_MOST + 1), &kind));
    CHECK_EQ_U64(test, kind, 0);
}

static void t_a_check_has_a_name_without_control_bytes_and_double_slashes(ctest_t *test) {
    static const char *const wrong[] = {"", "shop://lib/ds/box:box_test", "//", "a\nb", "a\x1F", "a\x7F", "a\xC3", "\xFF", "a\xC0\xAF"};
    static const char *const right[] = {"a", "/", "a/b/c", " ", "caf\xC3\xA9", "shop:limit:Queue 7"};
    uint64_t check = 0;
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK(test, !names_check(wrong[index]));
    for (size_t index = 0; index < sizeof right / sizeof right[0]; index++) CHECK(test, names_check(right[index]));
    CHECK(test, !fault_check_number((core_str_t){"a\0b", 3}, &check));
    CHECK(test, fault_check_number(row_of('a', FAULT_CHECK_NAME_MOST), &check));
    CHECK(test, !fault_check_number(row_of('a', FAULT_CHECK_NAME_MOST + 1), &check));
    CHECK_EQ_U64(test, check, 0);
}

CTEST_SUITE("fault_names",
            {"a_name_has_the_number_of_the_book_of_checks", t_a_name_has_the_number_of_the_book_of_checks},
            {"a_kind_has_the_number_of_its_name", t_a_kind_has_the_number_of_its_name},
            {"a_check_of_0_is_refused", t_a_check_of_0_is_refused},
            {"a_kind_of_0_becomes_1", t_a_kind_of_0_becomes_1},
            {"a_kind_is_named_with_small_letters_digits_blanks_and_dashes", t_a_kind_is_named_with_small_letters_digits_blanks_and_dashes},
            {"a_check_has_a_name_without_control_bytes_and_double_slashes", t_a_check_has_a_name_without_control_bytes_and_double_slashes})
