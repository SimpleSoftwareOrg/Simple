#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/brief_rows/brief_rows.h"
#include "apps/factory/clone_rows/clone_rows.h"
#include "apps/factory/scan_rows/scan_rows.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/brief/brief.h"

static brief_rows rows;

static brief_rows_spec good_spec(void) {
    brief_rows_spec spec = {.github = "/usr/bin/gh", .git = "/usr/bin/git", .install = "/usr/bin/install",
                            .home = "/srv/factory/work/gh", .config = "/data/settings/gh",
                            .blobs = "/srv/factory/blobs", .repository = "someone/clock"};
    return spec;
}

static void t_the_rows_name_the_brief_steps(ctest_t *test) {
    brief_rows_spec spec = good_spec();
    CHECK_EQ_U64(test, BRIEF_ROWS_COUNT, BRIEF_PROGRAMS);
    CHECK_EQ_U64(test, BRIEF_ROWS_ISSUE, BRIEF_PROGRAM_ISSUE);
    CHECK_EQ_U64(test, BRIEF_ROWS_HEAD, BRIEF_PROGRAM_HEAD);
    CHECK_EQ_U64(test, BRIEF_ROWS_RULES, BRIEF_PROGRAM_RULES);
    CHECK_EQ_U64(test, BRIEF_ROWS_PUT, BRIEF_PROGRAM_PUT);
    for (uint32_t index = 0; index < BRIEF_ROWS_COUNT; index++) {
        CHECK_EQ_STR(test, brief_rows_names[index], brief_programs[index]);
    }
    CHECK_EQ_STR(test, brief_scan_program, scan_rows_text_program);
    CHECK(test, brief_rows_build(&spec, &rows));
    CHECK_EQ_STR(test, rows.rows[BRIEF_ROWS_PUT].templates[3].prefix, brief_file);
}

static void t_the_gh_and_git_rows(ctest_t *test) {
    brief_rows_spec spec = good_spec();
    const procd_program *issue = &rows.rows[BRIEF_ROWS_ISSUE];
    const procd_program *head = &rows.rows[BRIEF_ROWS_HEAD];
    const procd_program *rules = &rows.rows[BRIEF_ROWS_RULES];
    CHECK(test, brief_rows_build(&spec, &rows));
    CHECK_EQ_STR(test, issue->name, "gh-issue");
    CHECK_EQ_STR(test, issue->path, "/usr/bin/gh");
    CHECK_EQ_U64(test, issue->env_count, 7u);
    CHECK_EQ_STR(test, issue->environment[2], "GH_PROMPT_DISABLED=1");
    CHECK_EQ_STR(test, issue->environment[5], "HOME=/srv/factory/work/gh");
    CHECK_EQ_STR(test, issue->environment[6], "GH_CONFIG_DIR=/data/settings/gh");
    CHECK_EQ_STR(test, head->name, "git-head");
    CHECK_EQ_STR(test, head->templates[2].prefix, "HEAD");
    CHECK(test, head->environment == clone_rows_environment);
    CHECK_EQ_STR(test, rules->path, "/usr/bin/git");
    CHECK(test, rules->templates[2].prefix == NULL);
    CHECK_EQ_STR(test, rules->templates[2].suffix, ":AGENTS.md");
    CHECK_EQ_U64(test, rules->templates[2].slot, PROCD_SLOT_IDENT);
    CHECK_EQ_U64(test, rules->template_count, 5);
    CHECK_EQ_STR(test, rules->templates[3].prefix, brief_rules_tree);
    CHECK_EQ_U64(test, rules->templates[3].slot, PROCD_SLOT_NONE);
    CHECK_EQ_STR(test, rules->templates[4].suffix, ":.github/factory/brief.md");
    CHECK_EQ_U64(test, rules->templates[4].slot, PROCD_SLOT_IDENT);
    CHECK_EQ_U64(test, rules->env_count, CLONE_ROWS_ENV_COUNT);
}

static void t_the_put_row_reads_the_blob_store(ctest_t *test) {
    brief_rows_spec spec = good_spec();
    const procd_program *put = &rows.rows[BRIEF_ROWS_PUT];
    CHECK(test, brief_rows_build(&spec, &rows));
    CHECK_EQ_STR(test, put->name, "install-brief");
    CHECK_EQ_STR(test, put->path, "/usr/bin/install");
    CHECK_EQ_U64(test, put->template_count, 4u);
    CHECK_EQ_STR(test, put->templates[0].prefix, "-m");
    CHECK_EQ_STR(test, put->templates[1].prefix, "0444");
    CHECK_EQ_STR(test, put->templates[2].prefix, "/srv/factory/blobs/");
    CHECK_EQ_U64(test, put->templates[2].slot, PROCD_SLOT_IDENT);
    CHECK_EQ_STR(test, put->templates[3].prefix, "brief.md");
    CHECK(test, put->templates == rows.put);
    CHECK_EQ_U64(test, put->env_count, 2u);
    CHECK_EQ_STR(test, put->environment[1], "PATH=/usr/bin:/bin");
    CHECK(test, !put->untrusted);
}

static void t_bad_paths_give_no_rows(ctest_t *test) {
    brief_rows_spec spec = good_spec();
    char long_path[CLONE_ROWS_PATH_MAX + 2];
    CHECK(test, brief_rows_spec_ok(&spec));
    spec.github = "gh";
    CHECK(test, !brief_rows_build(&spec, &rows));
    spec = good_spec();
    spec.blobs = "/data/../blobs";
    CHECK(test, !brief_rows_build(&spec, &rows));
    spec = good_spec();
    spec.home = NULL;
    CHECK(test, !brief_rows_spec_ok(&spec));
    spec = good_spec();
    spec.config = "gh";
    CHECK(test, !brief_rows_spec_ok(&spec));
    memset(long_path, 'a', sizeof long_path - 1u);
    long_path[0] = '/';
    long_path[sizeof long_path - 1u] = '\0';
    spec = good_spec();
    spec.install = long_path;
    CHECK(test, !brief_rows_build(&spec, &rows));
    spec = good_spec();
    CHECK(test, !brief_rows_build(NULL, &rows));
    CHECK(test, !brief_rows_build(&spec, NULL));
    CHECK(test, !brief_rows_spec_ok(NULL));
}

static void t_the_issue_row_asks_one_question(ctest_t *test) {
    static const char *const words[] = {"api", "graphql", "-F", "number=", "-f", NULL, "--jq", NULL};
    brief_rows_spec spec = good_spec();
    const procd_program *issue = &rows.rows[BRIEF_ROWS_ISSUE];
    CHECK(test, brief_rows_build(&spec, &rows));
    CHECK_EQ_U64(test, issue->template_count, 8u);
    for (uint32_t index = 0; index < 8u; index++) {
        if (words[index] != NULL) CHECK_EQ_STR(test, issue->templates[index].prefix, words[index]);
        CHECK(test, issue->templates[index].suffix == NULL);
        CHECK_EQ_U64(test, issue->templates[index].slot, index == 3u ? PROCD_SLOT_UINT : PROCD_SLOT_NONE);
    }
}

static void t_the_question_names_the_people_of_the_repository(ctest_t *test) {
    brief_rows_spec spec = good_spec();
    const procd_program *issue = &rows.rows[BRIEF_ROWS_ISSUE];
    const char *question = "query=query($number:Int!){repository(owner:\"someone\",name:\"clock\"){"
                           "assignableUsers(first:100){nodes{login}}issueOrPullRequest(number:$number){__typename "
                           "...on Issue{title body authorAssociation author{...on User{login}}labels(first:100){nodes{name}}}"
                           "...on PullRequest{title authorAssociation author{...on User{login}}}}}}";
    const char *card = ".data.repository|[.assignableUsers.nodes[].login]as$inside|.issueOrPullRequest|"
                       "{title,body,author_association:(if .author.login|type==\"string\"and IN($inside[])then\"COLLABORATOR\""
                       "else .authorAssociation end),pull_request:(.__typename!=\"Issue\"),"
                       "labels:[.labels.nodes[]?|{name}]}";
    CHECK(test, brief_rows_build(&spec, &rows));
    CHECK_EQ_STR(test, issue->templates[5].prefix, question);
    CHECK_EQ_STR(test, issue->templates[7].prefix, card);
}

static void t_a_repository_is_plain_and_the_longest_one_fits(ctest_t *test) {
    static char repository[CLONE_ROWS_REPOSITORY_MAX + 2];
    brief_rows_spec spec = good_spec();
    spec.repository = "someone/clock\"){x";
    CHECK(test, !brief_rows_build(&spec, &rows));
    spec.repository = NULL;
    CHECK(test, !brief_rows_build(&spec, &rows));
    memset(repository, 'a', sizeof repository - 1u);
    repository[1] = '/';
    spec.repository = repository;
    CHECK(test, !brief_rows_build(&spec, &rows));
    repository[CLONE_ROWS_REPOSITORY_MAX] = '\0';
    CHECK(test, brief_rows_build(&spec, &rows));
    CHECK(test, strstr(rows.question, "author{...on User{login}}}}}}") != NULL);
}

CTEST_SUITE("brief_rows",
            {"a_repository_is_plain_and_the_longest_one_fits", t_a_repository_is_plain_and_the_longest_one_fits},
            {"the_rows_name_the_brief_steps", t_the_rows_name_the_brief_steps},
            {"the_gh_and_git_rows", t_the_gh_and_git_rows},
            {"the_issue_row_asks_one_question", t_the_issue_row_asks_one_question},
            {"the_question_names_the_people", t_the_question_names_the_people_of_the_repository},
            {"the_put_row_reads_the_blob_store", t_the_put_row_reads_the_blob_store},
            {"bad_paths_give_no_rows", t_bad_paths_give_no_rows})
