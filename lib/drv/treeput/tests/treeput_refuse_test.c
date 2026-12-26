#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/treeput/tests/treeput_calls.h"
#include "lib/drv/treeput/tests/treeput_real.h"

enum { TEXT = 9, LONG_LINK = TREEPUT_LINK_ROOM };

static treeputreal real;
static treeputkit_tree tree;
static treeputkit_version version;
static core_str_t given;
static bool gives;
static char long_text[LONG_LINK + 1];

static bool give(void *context, const treerows_row *row, core_str_t *bytes) {
    (void)context;
    (void)row;
    *bytes = given;
    return gives;
}

static bool no_repository(void *context, const treeput_place *place, const treerows_entry *entry) {
    (void)context;
    return place->name == NULL || entry->row == NULL;
}

static treeput_config config_of(void) {
    return (treeput_config){.sys = &treeput_sys_libc, .source = {NULL, give, no_repository}, .folder = real.slot};
}

static treeput_rc lay_one(treerows_mode mode, core_str_t bytes, uint64_t size) {
    const treeput_config config = config_of();
    memset(&tree, 0, sizeof tree);
    if (!treeputkit_put(&tree, "a", mode, TEXT)) return TREEPUT_OK;
    tree.rows[0].size = size;
    treeputkit_make(&tree, &version);
    given = bytes;
    return treeput_init(&real.folder, &config) ? treeput_to(&real.folder, NULL, &version.view) : TREEPUT_OK;
}

static void t_what_is_not_given_leaves_the_folder_in_work(ctest_t *test) {
    CHECK(test, treeputreal_begin(&real));
    gives = false;
    CHECK_EQ_I64(test, lay_one(TREEROWS_PLAIN, core_str_from_cstr("abc"), 3), TREEPUT_NOT_GIVEN);
    gives = true;
    CHECK_EQ_I64(test, lay_one(TREEROWS_PLAIN, core_str_from_cstr("abc"), 4), TREEPUT_NOT_GIVEN);
    CHECK_EQ_I64(test, lay_one(TREEROWS_REPOSITORY, core_str_from_cstr(""), 0), TREEPUT_NOT_GIVEN);
    CHECK_EQ_I64(test, treeputreal_to(&real, &version, &version), TREEPUT_OK);
    CHECK(test, real.folder.report.anew);
    CHECK(test, treeputreal_end(&real));
}

static void t_a_target_that_no_link_can_have_is_refused(ctest_t *test) {
    CHECK(test, treeputreal_begin(&real));
    gives = true;
    memset(long_text, 'a', sizeof long_text);
    CHECK_EQ_I64(test, lay_one(TREEROWS_LINK, (core_str_t){long_text, LONG_LINK - 1}, LONG_LINK - 1), TREEPUT_OK);
    CHECK_EQ_I64(test, lay_one(TREEROWS_LINK, (core_str_t){long_text, LONG_LINK}, LONG_LINK), TREEPUT_NOT_GIVEN);
    CHECK_EQ_I64(test, lay_one(TREEROWS_LINK, core_str_from_cstr(""), 0), TREEPUT_NOT_GIVEN);
    CHECK_EQ_I64(test, lay_one(TREEROWS_LINK, (core_str_t){"a\0b", 3}, 3), TREEPUT_NOT_GIVEN);
    CHECK(test, treeputreal_end(&real));
}

static void t_a_path_that_leads_out_is_refused(ctest_t *test) {
    const treeput_config config = config_of();
    static const char *const bad[] = {"../a", "a/../../a", "/a", "a//b", "."};
    CHECK(test, treeputreal_begin(&real));
    for (size_t place = 0; place < sizeof bad / sizeof bad[0]; place++) {
        treerows_row row = treeputkit_row(TREEROWS_PLAIN, TEXT);
        treerows_view view = {.base = {&row, bad[place], 1, 0}};
        row.path_length = strlen(bad[place]) & UINT8_MAX;
        view.base.path_bytes = row.path_length;
        CHECK(test, treeput_init(&real.folder, &config));
        real.folder.config.folder = real.slot;
        CHECK_EQ_I64(test, treeput_to(&real.folder, NULL, &view), TREEPUT_ARGUMENT);
    }
    CHECK(test, treeputreal_outside_is_untouched(&real));
    CHECK(test, treeputreal_end(&real));
}

static void t_a_full_disk_is_named(ctest_t *test) {
    static const treeputkit_version nothing;
    CHECK(test, treeputreal_begin(&real));
    CHECK(test, treeputkit_put(&tree, "a", TREEROWS_PLAIN, TEXT));
    treeputkit_make(&tree, &version);
    CHECK_EQ_I64(test, treeputreal_to(&real, NULL, &nothing), TREEPUT_OK);
    for (uint32_t stop = 1; stop < 6; stop++) {
        treeputstop_after(stop);
        treeputstop_answer(ENOSPC);
        CHECK_EQ_I64(test, treeputreal_to(&real, &nothing, &version), TREEPUT_NO_ROOM);
        treeputstop_after(TREEPUTREAL_NEVER);
        CHECK_EQ_I64(test, treeputreal_to(&real, NULL, &nothing), TREEPUT_OK);
    }
    CHECK(test, treeputreal_end(&real));
}

static void t_a_config_with_a_gap_is_refused(ctest_t *test) {
    treeput_config config = config_of();
    treeput_sys sys = treeput_sys_libc;
    CHECK(test, treeput_init(&real.folder, &config));
    CHECK(test, !treeput_init(NULL, &config));
    CHECK(test, !treeput_init(&real.folder, NULL));
    CHECK_EQ_I64(test, treeput_to(&real.folder, NULL, NULL), TREEPUT_ARGUMENT);
    config.folder = -1;
    CHECK(test, !treeput_init(&real.folder, &config));
    config = config_of();
    config.source.repository = NULL;
    CHECK(test, !treeput_init(&real.folder, &config));
    config = config_of();
    config.source.bytes = NULL;
    CHECK(test, !treeput_init(&real.folder, &config));
    config = config_of();
    sys.allow = NULL;
    config.sys = &sys;
    CHECK(test, !treeput_init(&real.folder, &config));
}

static void t_no_folder_stays_open(ctest_t *test) {
    simrng_t random;
    int before;
    int after;
    CHECK(test, treeputreal_begin(&real));
    simrng_seed(&random, TEXT);
    before = dup(0);
    (void)close(before);
    for (uint32_t stop = 0; stop < 200; stop++) {
        treeputkit_change(&tree, &random, 9);
        treeputkit_make(&tree, &version);
        treeputstop_after(stop);
        (void)treeputreal_to(&real, NULL, &version);
    }
    after = dup(0);
    (void)close(after);
    CHECK_EQ_I64(test, after, before);
    CHECK(test, treeputreal_end(&real));
}

CTEST_SUITE("treeput_refuse",
            {"what_is_not_given_leaves_the_folder_in_work", t_what_is_not_given_leaves_the_folder_in_work},
            {"a_target_that_no_link_can_have_is_refused", t_a_target_that_no_link_can_have_is_refused},
            {"a_path_that_leads_out_is_refused", t_a_path_that_leads_out_is_refused},
            {"a_full_disk_is_named", t_a_full_disk_is_named},
            {"a_config_with_a_gap_is_refused", t_a_config_with_a_gap_is_refused},
            {"no_folder_stays_open", t_no_folder_stays_open})
