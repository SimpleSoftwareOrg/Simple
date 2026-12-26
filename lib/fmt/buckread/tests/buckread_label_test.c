#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "lib/fmt/buckread/tests/buckread_kit.h"

enum { LABEL_ROOM = 160 };

static buckread_item label_of(ctest_t *test, const char *text) {
    buckread_item label = {.sort = BUCKREAD_TEXT};
    CHECK(test, buckread_label(core_str_from_cstr(text), core_str_from_cstr("lib/a"), &label));
    CHECK_EQ_U64(test, label.sort, BUCKREAD_LABEL);
    return label;
}

static void expect_same(ctest_t *test, const char *left, const char *right, bool same) {
    buckread_item first = label_of(test, left);
    buckread_item second = label_of(test, right);
    CHECK_EQ_U64(test, buckread_same(&first, &second), same);
}

static void t_the_short_and_the_full_label_are_the_same(ctest_t *test) {
    CHECK_EQ_STR(test,
                 buckread_kit_show("c_test(name = \"x\", deps = [\":a\"])\nc_test(name = \"y\", deps = [\"//lib/a\"])\n"
                                   "c_test(name = \"z\", exported_deps = [\"//lib/a:a\"])\n"),
                 "2 c_test x: name = \"x\"; deps = [//lib/a:a]\n3 c_test y: name = \"y\"; deps = [//lib/a:a]\n"
                 "4 c_test z: name = \"z\"; exported_deps = [//lib/a:a]\n");
    expect_same(test, ":a", "//lib/a", true);
    expect_same(test, ":a", "//lib/a:a", true);
    expect_same(test, "//lib/a", "//lib/a:a", true);
    expect_same(test, "@gate//lib/a", "gate//lib/a:a", true);
    expect_same(test, ":a", "//lib/b:a", false);
    expect_same(test, ":a", "//lib/a:b", false);
    expect_same(test, ":a", "gate//lib/a:a", false);
}

static void expect_label(ctest_t *test, const char *package, const char *text, const char *full) {
    char file[LABEL_ROOM];
    char shown[LABEL_ROOM];
    (void)snprintf(file, sizeof file, "load(\"@gate//rules:c.bzl\", \"c_test\")\nc_test(name = \"x\", deps = [\"%s\"])\n", text);
    (void)snprintf(shown, sizeof shown, "2 c_test x: name = \"x\"; deps = [%s]\n", full);
    CHECK_EQ_STR(test, buckread_kit_whole(file, package), shown);
}

static void t_other_cells_and_the_root(ctest_t *test) {
    expect_label(test, "lib/a", "@gate//x:y", "gate//x:y");
    expect_label(test, "lib/a", "gate//ctest", "gate//ctest:ctest");
    expect_label(test, "lib/a", "//:top", "//:top");
    expect_label(test, "lib/a", "//lib/a:b/c", "//lib/a:b/c");
    expect_label(test, "", ":x", "//:x");
}

static void t_a_bad_label_is_refused(ctest_t *test) {
    static const char *const labels[] = {
        "x", ":", "//", "//lib/a:", "//lib//a:b", "/lib/a:b", "//lib/a/", "//lib/a:b:c", ":b:c", "//lib/a/...", "//lib/...:x", "//lib/a:...", ":...",
        "a b//c:d", "@//c:d", "@@gate//c:d", "",
    };
    for (size_t index = 0; index < sizeof labels / sizeof labels[0]; index++) {
        char text[LABEL_ROOM];
        char shown[LABEL_ROOM];
        (void)snprintf(text, sizeof text, "c_test(name = \"x\",\n deps = [\"//lib/b\",\n \"%s\"])\n", labels[index]);
        (void)snprintf(shown, sizeof shown, "bad label 3 %s", labels[index]);
        CHECK_EQ_STR(test, buckread_kit_show(text), shown);
    }
    CHECK_EQ_STR(test, buckread_kit_show("c_test(name = \"x\", deps = glob([\"//lib/a\"]))\n"), "bad label 2 //lib/a");
}

static void t_a_refused_label_changes_nothing(ctest_t *test) {
    buckread_item label = {.number = 7, .sort = BUCKREAD_NUMBER};
    CHECK(test, !buckread_label(core_str_from_cstr("gate//x:"), core_str_from_cstr("lib/a"), &label));
    CHECK_EQ_U64(test, label.number, 7);
    CHECK_EQ_U64(test, label.sort, BUCKREAD_NUMBER);
    CHECK_EQ_U64(test, label.cell.len, 0);
}

CTEST_SUITE("buckread_label", {"the_short_and_the_full_label_are_the_same", t_the_short_and_the_full_label_are_the_same},
            {"other_cells_and_the_root", t_other_cells_and_the_root}, {"a_bad_label_is_refused", t_a_bad_label_is_refused},
            {"a_refused_label_changes_nothing", t_a_refused_label_changes_nothing})
