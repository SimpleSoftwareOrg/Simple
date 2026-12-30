#include "ctest/ctest.h"
#include "lib/fmt/project_rows/project_rows.h"

static char name[PROJECT_ROWS_NAME_BYTES];

static void t_the_first_project_keeps_every_name(ctest_t *test) {
    for (size_t index = 0; index < PROJECT_ROWS_OWN; index++) {
        CHECK(test, project_rows_name(project_rows_programs[index], PROJECT_ROWS_FIRST, name, sizeof name));
        CHECK_EQ_STR(test, name, project_rows_programs[index]);
    }
}

static void t_another_project_has_rows_of_its_own(ctest_t *test) {
    CHECK(test, project_rows_name("docker", 2, name, sizeof name));
    CHECK_EQ_STR(test, name, "docker-p2");
    CHECK(test, project_rows_name("docker-2", 2, name, sizeof name));
    CHECK_EQ_STR(test, name, "docker-2-p2");
    CHECK(test, project_rows_name("gh-issue", 130, name, sizeof name));
    CHECK_EQ_STR(test, name, "gh-issue-p130");
    CHECK(test, project_rows_name("docker-harvest-again", UINT32_MAX, name, sizeof name));
    CHECK_EQ_STR(test, name, "docker-harvest-again-p4294967295");
}

static void t_a_row_that_names_no_project_is_shared(ctest_t *test) {
    static const char *const shared[] = {"docker-kill", "git-switch", "git-commit", "install-brief", "git-diff", "gh"};
    for (size_t index = 0; index < sizeof shared / sizeof shared[0]; index++) {
        CHECK(test, project_rows_name(shared[index], 2, name, sizeof name));
        CHECK_EQ_STR(test, name, shared[index]);
    }
}

static void t_no_project_and_no_room_give_no_name(ctest_t *test) {
    CHECK(test, !project_rows_name("docker", 0, name, sizeof name));
    CHECK(test, !project_rows_name("docker", 2, name, sizeof "docker-p2" - 1u));
    CHECK(test, project_rows_name("docker", 2, name, sizeof "docker-p2"));
}

static void t_a_folder_of_the_project_ends_like_its_rows(ctest_t *test) {
    CHECK(test, project_rows_place("mirror", PROJECT_ROWS_FIRST, name, sizeof name));
    CHECK_EQ_STR(test, name, "mirror");
    CHECK(test, project_rows_place("mirror", 2, name, sizeof name));
    CHECK_EQ_STR(test, name, "mirror-p2");
    CHECK(test, !project_rows_place("mirror", 0, name, sizeof name));
    CHECK(test, !project_rows_place("mirror", 2, name, sizeof "mirror-p2" - 1u));
}

static void t_only_the_rows_of_the_list_belong_to_a_project(ctest_t *test) {
    CHECK(test, project_rows_own_name("gh-issue"));
    CHECK(test, !project_rows_own_name("gh"));
    CHECK(test, !project_rows_own_name("gh-issue-p2"));
}

CTEST_SUITE("project_rows",
            {"a_folder_of_the_project_ends_like_its_rows", t_a_folder_of_the_project_ends_like_its_rows},
            {"only_the_rows_of_the_list_belong_to_a_project", t_only_the_rows_of_the_list_belong_to_a_project},
            {"the_first_project_keeps_every_name", t_the_first_project_keeps_every_name},
            {"another_project_has_rows_of_its_own", t_another_project_has_rows_of_its_own},
            {"a_row_that_names_no_project_is_shared", t_a_row_that_names_no_project_is_shared},
            {"no_project_and_no_room_give_no_name", t_no_project_and_no_room_give_no_name})
