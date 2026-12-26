#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/desksite/tests/desksite_fixture.h"

static desksite_t path_site;

static void desksite_load(ctest_t *test) {
    desksite_error_t err = {DESKSITE_OK, 0};
    CHECK_EQ_U64(test, desksite_parse(desksite_fixture_example(), &path_site, &err), DESKSITE_OK);
}

static void desksite_expect_path(ctest_t *test, const char *path, desksite_path_verdict want) {
    CHECK_EQ_U64(test, desksite_judge_path(&path_site, core_str_from_cstr(path)), want);
}

static void desksite_test_listed_paths_are_allowed(ctest_t *test) {
    desksite_load(test);
    desksite_expect_path(test, "/new", DESKSITE_PATH_ALLOWED);
    desksite_expect_path(test, "/event/1", DESKSITE_PATH_ALLOWED);
    desksite_expect_path(test, "/event/", DESKSITE_PATH_ALLOWED);
    desksite_expect_path(test, "/%6Eew", DESKSITE_PATH_ALLOWED);
    desksite_expect_path(test, "/newer", DESKSITE_PATH_NOT_LISTED);
    desksite_expect_path(test, "/new/", DESKSITE_PATH_NOT_LISTED);
    desksite_expect_path(test, "/New", DESKSITE_PATH_NOT_LISTED);
    desksite_expect_path(test, "/account", DESKSITE_PATH_NOT_LISTED);
    CHECK_EQ_U64(test, desksite_judge_path(NULL, core_str_from_cstr("/new")), DESKSITE_PATH_NOT_NORMAL);
}

static void desksite_test_never_paths_hold_in_every_spelling(ctest_t *test) {
    desksite_load(test);
    desksite_expect_path(test, "/event/delete/1", DESKSITE_PATH_NEVER);
    desksite_expect_path(test, "/event/delete", DESKSITE_PATH_NEVER);
    desksite_expect_path(test, "/event/Delete/1", DESKSITE_PATH_NEVER);
    desksite_expect_path(test, "/event/DELETE", DESKSITE_PATH_NEVER);
    desksite_expect_path(test, "/event/%64elete/1", DESKSITE_PATH_NEVER);
    desksite_expect_path(test, "/event/%44%45lete/1", DESKSITE_PATH_NEVER);
    desksite_expect_path(test, "/event/close", DESKSITE_PATH_NEVER);
    desksite_expect_path(test, "/event/close/", DESKSITE_PATH_NEVER);
    desksite_expect_path(test, "/event/closed", DESKSITE_PATH_ALLOWED);
    desksite_expect_path(test, "/event/deleted", DESKSITE_PATH_ALLOWED);
}

static const char *const path_unclear[] = {
    "",
    "/",
    "new",
    "//new",
    "/event//1",
    "/event/./1",
    "/event/../new",
    "/event/%2e%2e/new",
    "/event/%2E/new",
    "/event%2fdelete",
    "/event/%2564elete",
    "/event/%",
    "/event/%6",
    "/event/%zz",
    "/event/%00",
    "/event/%c3%a9",
    "/event/1?next=2",
    "/event/1#top",
    "/event/1;a",
    "/event\\1",
    "/https://form.test.example/new",
    "https://form.test.example/new",
    "/event/user@form.test.example",
};

static void desksite_test_unclear_paths_are_refused(ctest_t *test) {
    desksite_load(test);
    for (size_t idx = 0; idx < sizeof path_unclear / sizeof path_unclear[0]; idx++) {
        desksite_expect_path(test, path_unclear[idx], DESKSITE_PATH_NOT_NORMAL);
    }
}

static void desksite_test_a_host_in_the_path_needs_its_own_line(ctest_t *test) {
    desksite_load(test);
    desksite_expect_path(test, "/out/form.test.example", DESKSITE_PATH_ALLOWED);
    desksite_expect_path(test, "/event/other.example", DESKSITE_PATH_NOT_LISTED);
    desksite_expect_path(test, "/event/other.example/1", DESKSITE_PATH_NOT_LISTED);
    desksite_expect_path(test, "/event/other%2eexample", DESKSITE_PATH_NOT_LISTED);
    desksite_expect_path(test, "/event/1.2", DESKSITE_PATH_ALLOWED);
}

static void desksite_test_length_limit(ctest_t *test) {
    char path[258];
    desksite_load(test);
    memset(path, 'a', sizeof path);
    memcpy(path, "/event/", 7);
    CHECK_EQ_U64(test, desksite_judge_path(&path_site, (core_str_t){path, 256}), DESKSITE_PATH_ALLOWED);
    CHECK_EQ_U64(test, desksite_judge_path(&path_site, (core_str_t){path, 257}), DESKSITE_PATH_NOT_NORMAL);
}

static void desksite_test_hosts(ctest_t *test) {
    desksite_load(test);
    CHECK(test, desksite_lists_host(&path_site, core_str_from_cstr("form.test.example")));
    CHECK(test, desksite_lists_host(&path_site, core_str_from_cstr("a.media.test.example")));
    CHECK(test, !desksite_lists_host(&path_site, core_str_from_cstr("media.test.example")));
    CHECK(test, !desksite_lists_host(&path_site, core_str_from_cstr("ads.test.example")));
    CHECK(test, !desksite_lists_host(&path_site, core_str_from_cstr("other.example")));
    CHECK(test, !desksite_lists_host(&path_site, core_str_from_cstr("FORM.test.example")));
    CHECK(test, !desksite_lists_host(&path_site, core_str_from_cstr("*.media.test.example")));
    CHECK(test, !desksite_lists_host(NULL, core_str_from_cstr("form.test.example")));
}

CTEST_SUITE("desksite_path",
            {"listed_paths_are_allowed", desksite_test_listed_paths_are_allowed},
            {"never_paths_hold_in_every_spelling", desksite_test_never_paths_hold_in_every_spelling},
            {"unclear_paths_are_refused", desksite_test_unclear_paths_are_refused},
            {"a_host_in_the_path_needs_its_own_line", desksite_test_a_host_in_the_path_needs_its_own_line},
            {"length_limit", desksite_test_length_limit},
            {"hosts", desksite_test_hosts})
