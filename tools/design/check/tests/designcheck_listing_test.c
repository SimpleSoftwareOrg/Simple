#include <dirent.h>
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/design/check/src/designcheck_fs.h"
#include "tools/design/check/tests/designcheck_kit.h"

enum { LISTED_ENTRIES = 6 };

static const char *const listed_names[] = {"door.design", "entry.design", "book.design", "analysis.design"};
static uint32_t entries_left;
static char plan_text[4096];

static struct dirent *next_until_fault(DIR *dir) {
    if (entries_left == 0u) {
        errno = EIO;
        return NULL;
    }
    entries_left--;
    return readdir(dir);
}

static struct dirent *next_with_old_errno(DIR *dir) {
    struct dirent *entry = readdir(dir);
    if (entry != NULL) errno = EIO;
    return entry;
}

static void put_folder(ctest_t *test) {
    core_str_t plan = designcheck_kit_replace((designcheck_edit_buf){plan_text, sizeof plan_text}, designcheck_kit_analysis(),
                                              "release step all\n", "release step bogus\n");
    CHECK(test, plan.len > 0u);
    CHECK(test, designcheck_kit_make_dir());
    designcheck_kit_write(listed_names[0], designcheck_kit_root_design());
    designcheck_kit_write(listed_names[1], designcheck_kit_mid_design());
    designcheck_kit_write(listed_names[2], designcheck_kit_leaf_design());
    designcheck_kit_write(listed_names[3], plan);
}

static void drop_folder(void) {
    for (size_t index = 0; index < sizeof listed_names / sizeof listed_names[0]; index++) designcheck_kit_drop(listed_names[index]);
    designcheck_kit_drop_dir();
}

static int run_listing(designcheck_next_entry next) {
    static const core_str_t figures[] = {{"door.refused", 12}};
    designcheck_options options = {.figures = figures, .figure_count = 1u};
    designcheck_reset(&designcheck_kit_state);
    return designcheck_run_listing(designcheck_kit_dir(), &options, &designcheck_kit_state, next);
}

static void t_a_listing_that_breaks_off_is_exit_2(ctest_t *test) {
    put_folder(test);
    for (uint32_t whole = 0; whole <= LISTED_ENTRIES; whole++) {
        entries_left = whole;
        CHECK_EQ_U64(test, (uint64_t)run_listing(next_until_fault), 2u);
        CHECK_EQ_U64(test, designcheck_kit_state.error_count, 1u);
        CHECK_EQ_STR(test, designcheck_kit_state.error.rule, "unreadable_folder");
        CHECK_EQ_U64(test, designcheck_kit_state.error.line, 0u);
        CHECK(test, core_str_eq(designcheck_kit_state.error.file, core_str_from_cstr(designcheck_kit_dir())));
        CHECK_EQ_U64(test, entries_left, 0u);
    }
    drop_folder();
}

static void t_an_old_errno_is_no_fault_of_the_listing(ctest_t *test) {
    put_folder(test);
    CHECK_EQ_U64(test, (uint64_t)run_listing(next_with_old_errno), 1u);
    CHECK_EQ_U64(test, designcheck_kit_state.finding_count, 1u);
    CHECK(test, designcheck_kit_has_finding("analysis.design", 13u, "plan_unknown_word"));
    drop_folder();
}

CTEST_SUITE("designcheck_listing",
            {"a_listing_that_breaks_off_is_exit_2", t_a_listing_that_breaks_off_is_exit_2},
            {"an_old_errno_is_no_fault_of_the_listing", t_an_old_errno_is_no_fault_of_the_listing})
