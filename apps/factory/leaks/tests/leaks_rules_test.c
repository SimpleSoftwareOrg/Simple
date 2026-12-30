#include <stddef.h>
#include <stdint.h>

#include "apps/factory/leaks/leaks_rules.h"
#include "apps/factory/leaks/leaks_scan.h"
#include "ctest/ctest.h"
#include "lib/base/core/str.h"

static bool rules_have(const char *text) {
    const core_str_t rules = {(const char *)factory_leaks_rules, factory_leaks_rules_len};
    return core_str_find(rules, core_str_from_cstr(text)) < rules.len;
}

static bool scan_has(const char *text) {
    const core_str_t scan = {(const char *)factory_leaks_scan, factory_leaks_scan_len};
    return core_str_find(scan, core_str_from_cstr(text)) < scan.len;
}

static void t_the_shipped_rules_know_each_login(ctest_t *test) {
    CHECK(test, rules_have("regex = '''ya29\\.[A-Za-z0-9_.-]{16,}'''"));
    CHECK(test, rules_have("regex = '''1//0[A-Za-z0-9_-]{16,}'''"));
    CHECK(test, rules_have("regex = '''sk-ant-[A-Za-z0-9_-]{16,}'''"));
}

static void t_the_shipped_scan_tries_a_made_up_login_of_claude(ctest_t *test) {
    CHECK(test, scan_has("\"x sk-ant-made-up-by-the-self-test-"));
}

CTEST_SUITE("factory_leaks_rules", {"the_shipped_rules_know_each_login", t_the_shipped_rules_know_each_login},
            {"the_shipped_scan_tries_a_made_up_login_of_claude", t_the_shipped_scan_tries_a_made_up_login_of_claude})
