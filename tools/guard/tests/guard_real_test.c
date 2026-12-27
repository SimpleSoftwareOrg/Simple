#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "tools/guard/guard_baseline.h"
#include "tools/guard/guard_corners.h"
#include "tools/guard/guard_evscopes.h"
#include "tools/guard/guard_files.h"
#include "tools/guard/guard_known.h"
#include "tools/guard/guard_till.h"
#include "tools/guard/tests/guard_kit.h"


static const char finding[] =
    "1\t13\tcyclomatic-complexity\t//lib/base/core:buf_test\tlib/base/core/tests/buf_test.c\tt_put_u64_capacity_boundaries\t{\"limit\":10}\n";
static const char tests_aside[] = "# set aside\nsimple//lib/ds/alpha:alpha_test order  fails at midnight; https://example.invalid/issues/7\n";

typedef struct real_copy {
    const char *ending;
    const unsigned char *text;
} real_copy;

static const real_copy scopes_copy = {"/evscopes.toml", guard_evscopes};
static const real_copy known_copy = {"/known.tsv", guard_known};
static const real_copy corners_copy = {"/corners.tsv", guard_corners};
static const real_copy baseline_copy = {"/baseline.tsv", guard_baseline};
static const real_copy files_copy = {"guard/files.tsv", guard_files};
static const real_copy till_copy = {"/till.lock", guard_till};

static const char *text_of(const unsigned char *bytes) {
    return (const char *)bytes;
}

static int32_t edited(ctest_t *test, const real_copy *copy, const char *from, const char *into) {
    const guard_kit_edit edit = {.path = guard_kit_named(text_of(guard_files), copy->ending), .text = text_of(copy->text), .from = from, .into = into};
    CHECK(test, guard_kit_begin(text_of(guard_files)));
    return guard_kit_edited(&edit);
}

static int32_t scopes(ctest_t *test, const char *from, const char *into) {
    return edited(test, &scopes_copy, from, into);
}

static int32_t changed(ctest_t *test, const char *path, const char *before, const char *after) {
    static char line[256];
    CHECK(test, guard_kit_begin(text_of(guard_files)));
    CHECK(test, guard_kit_both(path, before, after));
    (void)snprintf(line, sizeof line, "%s\n", path);
    return guard_kit_run(line);
}

static void t_a_new_tool_in_checked_asks_nobody_but_readers(ctest_t *test) {
    CHECK_EQ_I64(test, scopes(test, "    \"tools/dump\",\n", "    \"tools/dump\",\n    \"tools/new\",\n"), GUARD_TWO_READERS);
    CHECK(test, guard_kit_out("/evscopes.toml\tstricter\n"));
    CHECK_EQ_I64(test, scopes(test, "exempt = [\"gate\", ", "exempt = [\"gate\", \"tools/new\", "), GUARD_OWNER);
    CHECK(test, guard_kit_out("/evscopes.toml\tlooser"));
}

static void t_each_part_of_the_scopes_has_its_direction(ctest_t *test) {
    CHECK_EQ_I64(test, scopes(test, "    \"tools/dump\",\n", ""), GUARD_OWNER);
    CHECK_EQ_I64(test, scopes(test, "fragments = [\n", "fragments = [\n    \"apps/new.h\",\n"), GUARD_OWNER);
    CHECK_EQ_I64(test, scopes(test, "roots = []", "roots = [\"systems/new\"]"), GUARD_OWNER);
    CHECK_EQ_I64(test, scopes(test, "view_may_use = [", "view_may_use = [\"lib/new\", "), GUARD_OWNER);
    CHECK_EQ_I64(test, scopes(test, "\"systems/access\"", "\"systems/access\", \"systems/new\""), GUARD_TWO_READERS);
    CHECK_EQ_I64(test, scopes(test, "allowed = 5", "allowed = 6"), GUARD_OWNER);
}

static void t_a_test_set_aside_asks_for_the_owner(ctest_t *test) {
    CHECK_EQ_I64(test, changed(test, ".github/ci/quarantine.txt", "# set aside\n", tests_aside), GUARD_OWNER);
    CHECK_EQ_I64(test, changed(test, ".github/ci/quarantine.txt", tests_aside, "# set aside\n"), GUARD_TWO_READERS);
}

static void t_a_shorter_list_of_findings_asks_for_two_readers(ctest_t *test) {
    CHECK_EQ_I64(test, edited(test, &baseline_copy, finding, ""), GUARD_TWO_READERS);
    CHECK_EQ_I64(test, edited(test, &baseline_copy, "1\t13\t", "1\t12\t"), GUARD_TWO_READERS);
    CHECK_EQ_I64(test, edited(test, &baseline_copy, "1\t13\t", "1\t14\t"), GUARD_OWNER);
    CHECK_EQ_I64(test, edited(test, &baseline_copy, "1\t13\t", "2\t13\t"), GUARD_OWNER);
    CHECK_EQ_I64(test, edited(test, &baseline_copy, "7\t0\t", "6\t0\t"), GUARD_TWO_READERS);
}

static void t_a_check_goes_only_with_the_owner(ctest_t *test) {
    static const char line[] = "check:clone\tgate\tnone\talways\t-\tThe judged tree is a clean copy of exactly this commit.\n";
    CHECK_EQ_I64(test, edited(test, &known_copy, line, ""), GUARD_OWNER);
    CHECK_EQ_I64(test, edited(test, &known_copy, "check:clone\t", "check:new\tgate\tnone\talways\t-\tNew.\ncheck:clone\t"), GUARD_TWO_READERS);
    CHECK_EQ_I64(test, edited(test, &known_copy, "check:clone\t", "check:new\tgate\tnone\ttrial\t-\tNew.\ncheck:clone\t"), GUARD_OWNER);
    CHECK_EQ_I64(test, edited(test, &known_copy, "check:clone\t", "check:new\tgate\tnone\tremoved\t-\tNew.\ncheck:clone\t"), GUARD_OWNER);
    CHECK_EQ_I64(test, edited(test, &known_copy, "The judged tree is", "The tree is"), GUARD_TWO_READERS);
}

static void t_a_folder_that_went_away_asks_two_readers(ctest_t *test) {
    CHECK_EQ_I64(test, edited(test, &corners_copy, "4\tapps/club\there\n", "4\tapps/club\tgone\n"), GUARD_TWO_READERS);
    CHECK_EQ_I64(test, edited(test, &corners_copy, "4\tapps/club\there\n", ""), GUARD_OWNER);
}

static void t_the_rest_of_the_list_asks_as_it_should(ctest_t *test) {
    CHECK_EQ_I64(test, edited(test, &files_copy, "gate\tjudge\n", ""), GUARD_OWNER);
    CHECK_EQ_I64(test, edited(test, &files_copy, "gate\tjudge\n", "gate\tjudge\nlib/new\tsealed\n"), GUARD_TWO_READERS);
    CHECK_EQ_I64(test, changed(test, "tools/checks/stage.tsv", "record\t2026-12-25\n", "record\t2026-12-25\nrepair\t2027-01-25\n"), GUARD_OWNER);
    CHECK_EQ_I64(test, changed(test, "tools/checks/gone.tsv", "# none\n", "# none\n40\t2027-01-25\n"), GUARD_OWNER);
    CHECK_EQ_I64(test, changed(test, "tools/checks/known.py", "code = 1\n", "code = 0\n"), GUARD_OWNER);
    CHECK_EQ_I64(test, changed(test, "tools/realgit/run.sh", "exit 1\n", "exit 0\n"), GUARD_OWNER);
    CHECK_EQ_I64(test, changed(test, "apps/factory/clone_rows/src/clone_rows.c", "return false;\n", "return true;\n"), GUARD_OWNER);
    CHECK_EQ_I64(test, changed(test, ".github/runner-budget.json", "60\n", "90\n"), GUARD_OWNER);
    CHECK_EQ_I64(test, changed(test, ".github/ci/test.sh", "one\n", "one\ntwo\n"), GUARD_OWNER);
    CHECK_EQ_I64(test, changed(test, ".github/workflows/new.yml", "one\n", "one\ntwo\n"), GUARD_OWNER);
    CHECK_EQ_I64(test, changed(test, ".github/ci/timings.tsv", "one\n", "two\n"), GUARD_NOBODY);
}

static void t_a_second_package_that_may_open_files_asks_the_owner(ctest_t *test) {
    static const char one[] = "[rigor]\n  dl_packages = lib/io/one\n";
    static const char two[] = "[rigor]\n  dl_packages = lib/io/one lib/io/two\n";
    CHECK_EQ_I64(test, changed(test, ".buckconfig", one, two), GUARD_OWNER);
    CHECK_EQ_I64(test, changed(test, ".buckconfig", "[rigor]\n", one), GUARD_OWNER);
}

static int32_t judged(ctest_t *test, const char *path) {
    static char paths[256];
    CHECK(test, guard_kit_both(path, "one\n", "two\n"));
    (void)snprintf(paths, sizeof paths, "%s\n%s\n", path, guard_list_path);
    return guard_kit_run(paths);
}

static void t_who_judges_an_agent_changes_only_with_the_owner(ctest_t *test) {
    static const char *const paths[] = {"apps/factory/reader/rules.md", "systems/factory_work/run/brief/src/brief_render.c", "lib/fmt/briefform/briefform.h",
                                        "apps/factory/out/allowed.txt", "apps/factory/image/opencode.json", "apps/factory/container/src/container_policy.c",
                                        "apps/factory/scan/scan.h", "apps/factory/leaks/leaks.toml", "apps/factory/loop/README.md",
                                        "apps/factory/scan_rows/scan_rows.h", "lib/ds/guardfiles/guardfiles.h", "lib/ds/judgechange/judgechange.h",
                                        "lib/ds/readers/readers.h", "tools/guard/guard.h", "tools/guard/BUCK",
                                        "systems/factory_work/run/patch/patch.h", "tools/guard/src/guard_look.c",
                                        ".github/factory/brief.md", ".github/factory/more.md"};
    for (size_t index = 0; index < sizeof paths / sizeof paths[0]; index++) {
        CHECK_EQ_I64(test, changed(test, paths[index], "one\n", "two\n"), GUARD_OWNER);
    }
}

static void t_a_judge_that_leaves_the_list_in_the_same_change_asks_the_owner(ctest_t *test) {
    CHECK_EQ_I64(test, edited(test, &files_copy, "apps/factory/reader\tsealed\n", ""), GUARD_OWNER);
    CHECK_EQ_I64(test, judged(test, "apps/factory/reader/rules.md"), GUARD_OWNER);
    CHECK(test, guard_kit_out("apps/factory/reader/rules.md\tnot known"));
}

static void t_a_longer_lock_file_asks_the_owner_because_of_its_last_line(ctest_t *test) {
    CHECK_EQ_I64(test, edited(test, &till_copy, "head 19 ", "19 till.new 00\nhead 20 "), GUARD_OWNER);
    CHECK_EQ_I64(test, edited(test, &till_copy, "head 19 ", "19 till.new 00\nhead 19 "), GUARD_TWO_READERS);
    CHECK_EQ_I64(test, edited(test, &till_copy, "range field order 1 4294967295\n", ""), GUARD_OWNER);
}

CTEST_SUITE("guard_real",
            {"a_new_tool_in_checked_asks_nobody_but_readers", t_a_new_tool_in_checked_asks_nobody_but_readers},
            {"each_part_of_the_scopes_has_its_direction", t_each_part_of_the_scopes_has_its_direction},
            {"a_test_set_aside_asks_for_the_owner", t_a_test_set_aside_asks_for_the_owner},
            {"a_shorter_list_of_findings_asks_for_two_readers", t_a_shorter_list_of_findings_asks_for_two_readers},
            {"a_check_goes_only_with_the_owner", t_a_check_goes_only_with_the_owner},
            {"a_folder_that_went_away_asks_two_readers", t_a_folder_that_went_away_asks_two_readers},
            {"the_rest_of_the_list_asks_as_it_should", t_the_rest_of_the_list_asks_as_it_should},
            {"a_second_package_that_may_open_files_asks_the_owner", t_a_second_package_that_may_open_files_asks_the_owner},
            {"who_judges_an_agent_changes_only_with_the_owner", t_who_judges_an_agent_changes_only_with_the_owner},
            {"a_judge_that_leaves_the_list_in_the_same_change_asks_the_owner", t_a_judge_that_leaves_the_list_in_the_same_change_asks_the_owner},
            {"a_longer_lock_file_asks_the_owner_because_of_its_last_line",
             t_a_longer_lock_file_asks_the_owner_because_of_its_last_line})
