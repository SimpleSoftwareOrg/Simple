#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/package/parts.h"
#include "ctest/ctest.h"
#include "lib/base/core/str.h"

enum { ROWS = 64 };

typedef struct parts_row {
    core_str_t name;
    core_str_t kind;
    core_str_t from;
} parts_row;

static parts_row rows[ROWS];

static bool read_row(core_str_t line, parts_row *row) {
    core_str_t rest;
    const core_str_t space = core_str_from_cstr(" ");
    return core_str_split_once(line, space, &row->name, &rest) && core_str_split_once(rest, space, &row->kind, &row->from) &&
           row->name.len > 0 && row->from.len > 0;
}

static uint32_t read_rows(void) {
    core_str_t rest = {(const char *)factory_package_parts, factory_package_parts_len};
    core_str_t line;
    uint32_t count = 0;
    while (count < ROWS && core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (!read_row(line, &rows[count])) return 0;
        count++;
    }
    return rest.len == 0 ? count : 0;
}

static uint32_t named(uint32_t count, core_str_t name) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) found += core_str_eq(rows[index].name, name) ? 1u : 0u;
    return found;
}

static bool known_kind(core_str_t kind) {
    return core_str_eq(kind, core_str_from_cstr("tree")) || core_str_eq(kind, core_str_from_cstr("program")) ||
           core_str_eq(kind, core_str_from_cstr("given"));
}

static void t_each_part_has_one_row(ctest_t *test) {
    const uint32_t count = read_rows();
    CHECK(test, count > 0);
    for (uint32_t index = 0; index < count; index++) {
        CHECK(test, known_kind(rows[index].kind));
        CHECK_EQ_U64(test, named(count, rows[index].name), 1);
        CHECK(test, !core_str_starts_with(rows[index].name, core_str_from_cstr("window/")));
    }
}

static void t_what_keep_and_scan_need_is_there(ctest_t *test) {
    static const char *const needed[] = {
        "factory",
        "keep",
        "factory-call",
        "factory-check",
        "factory-handback",
        "launch",
        "leaks/factory-scan",
        "leaks/factory-said",
        "leaks/leaks.toml",
        "leaks/no.key",
        "leaks/gitleaks",
        "leaks/factory-disk",
        "leaks/factory-scan-key",
        "leaks/factory-said-words",
        "out/factory-out",
        "out/allowed.txt",
    };
    const uint32_t count = read_rows();
    for (size_t index = 0; index < sizeof needed / sizeof needed[0]; index++) {
        CHECK_EQ_U64(test, named(count, core_str_from_cstr(needed[index])), 1);
    }
}

static void t_the_loop_has_its_guard_beside_it(ctest_t *test) {
    const uint32_t count = read_rows();
    CHECK_EQ_U64(test, named(count, core_str_from_cstr("loop/factory-loop")), 1);
    CHECK_EQ_U64(test, named(count, core_str_from_cstr("loop/guard")), 1);
}

CTEST_SUITE("factory_parts", {"each_part_has_one_row", t_each_part_has_one_row},
            {"what_keep_and_scan_need_is_there", t_what_keep_and_scan_need_is_there},
            {"the_loop_has_its_guard_beside_it", t_the_loop_has_its_guard_beside_it})
