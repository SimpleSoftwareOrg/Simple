#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/straywork/straylist.h"

enum { TEST_TEXT_MAX = 512 };

static straylist test_list;
static char test_text[TEST_TEXT_MAX];

static bool straylist_test_read(const char *names, const char *groups) {
    return straylist_read(&test_list, core_str_from_cstr(names), core_str_from_cstr(groups));
}

static uint32_t straylist_test_find(const char *name) {
    return straylist_find(&test_list, core_str_from_cstr(name));
}

static bool straylist_test_booked(const char *group) {
    return straylist_booked(&test_list, core_str_from_cstr(group));
}

static const char *straylist_test_many(const char *part, uint32_t count) {
    size_t used = 0;
    for (uint32_t index = 0; index < count; index++) {
        used += (size_t)snprintf(test_text + used, sizeof test_text - used, "%s%s", index > 0u ? "," : "", part);
    }
    return test_text;
}

static void t_lists_are_read(ctest_t *test) {
    CHECK(test, straylist_test_read("cc1,ld.lld,flutter_tester", "/work/box,/user.slice/agent-"));
    CHECK_EQ_U64(test, test_list.names, 3);
    CHECK_EQ_U64(test, test_list.groups, 2);
    CHECK(test, core_str_eq(test_list.name[1], core_str_from_cstr("ld.lld")));
    CHECK(test, core_str_eq(test_list.group[1], core_str_from_cstr("/user.slice/agent-")));
    CHECK(test, straylist_test_read(straylist_test_many("c", STRAYLIST_NAMES_MAX), "/a"));
    CHECK_EQ_U64(test, test_list.names, STRAYLIST_NAMES_MAX);
    CHECK(test, straylist_test_read("Az09._+-", straylist_test_many("/a", STRAYLIST_GROUPS_MAX)));
    CHECK_EQ_U64(test, test_list.groups, STRAYLIST_GROUPS_MAX);
}

static void t_bad_lists_are_refused(ctest_t *test) {
    static const char *const names[] = {"", "cc1,", ",cc1", "cc1,,ld", "c c", "a/b", "abcdefghijklmnopqrstuvwxyzabcdef"};
    static const char *const groups[] = {"", "work", "/", "/work,", "/work,,/box", "/work,box"};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, !straylist_test_read(names[index], "/work"));
    }
    for (size_t index = 0; index < sizeof groups / sizeof groups[0]; index++) {
        CHECK(test, !straylist_test_read("cc1", groups[index]));
    }
    CHECK(test, !straylist_test_read(straylist_test_many("c", STRAYLIST_NAMES_MAX + 1), "/work"));
    CHECK(test, !straylist_test_read("cc1", straylist_test_many("/a", STRAYLIST_GROUPS_MAX + 1)));
    CHECK(test, straylist_test_read("abcdefghijklmnopqrstuvwxyzabcde", "/w"));
}

static void t_a_long_name_is_compared_with_15_bytes(ctest_t *test) {
    CHECK(test, straylist_test_read("flutter_tester_long,cc1", "/work"));
    CHECK_EQ_U64(test, straylist_test_find("flutter_tester_"), 0);
    CHECK_EQ_U64(test, straylist_test_find("cc1"), 1);
    CHECK_EQ_U64(test, straylist_test_find("cc1plus"), STRAYLIST_NO_NAME);
    CHECK_EQ_U64(test, straylist_test_find("cc"), STRAYLIST_NO_NAME);
    CHECK_EQ_U64(test, straylist_test_find(""), STRAYLIST_NO_NAME);
}

static void t_a_group_is_compared_by_its_beginning(ctest_t *test) {
    CHECK(test, straylist_test_read("cc1", "/none,/work/box"));
    CHECK(test, straylist_test_booked("/work/box"));
    CHECK(test, straylist_test_booked("/work/box/one"));
    CHECK(test, straylist_test_booked("/work/box2"));
    CHECK(test, !straylist_test_booked("/work"));
    CHECK(test, !straylist_test_booked("/other/work/box"));
    CHECK(test, straylist_test_read("cc1", "/work/box/"));
    CHECK(test, !straylist_test_booked("/work/box"));
    CHECK(test, !straylist_test_booked("/work/box2"));
}

CTEST_SUITE("straylist",
            {"lists_are_read", t_lists_are_read},
            {"bad_lists_are_refused", t_bad_lists_are_refused},
            {"a_long_name_is_compared_with_15_bytes", t_a_long_name_is_compared_with_15_bytes},
            {"a_group_is_compared_by_its_beginning", t_a_group_is_compared_by_its_beginning})
