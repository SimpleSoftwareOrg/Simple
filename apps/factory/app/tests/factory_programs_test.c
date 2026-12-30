#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_programs.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/run_issues/run_issues.h"
#include "systems/factory_work/run/run_names/run_names.h"

static const char *const true_word[] = {"true"};
static factory_programs programs;
static const container_mount run_mounts[] = {
    {.source = "/srv/factory/work/runs", .target = "/work/repo", .per_run = true},
    {.source = "/srv/factory/work/cache", .target = "/cache", .per_run = true},
    {.source = "/srv/factory/work/briefs", .target = "/work/brief", .per_run = true, .read_only = true}};

static factory_programs_spec small;

static factory_programs_spec *small_spec(void) {
    container_spec container = {.docker = "/usr/bin/docker", .prefix = "factory",
                                .image = "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c",
                                .command = true_word, .mounts = run_mounts, .mount_count = 3, .memory_bytes = 67108864u, .command_count = 1, .cpu_millis = 1000,
                                .pids = 64};
    small = (factory_programs_spec){
        .container = container,
        .beside = {container, container, container},
        .clone = {.git = "/usr/bin/git", .usage = "/usr/bin/du", .mirror = "/srv/factory/work/mirror",
                  .hooks = "/srv/factory/work/hooks", .gate = "/srv/factory/work/gate-mirror",
                  .blobs = "/srv/factory/blobs"},
        .brief = {.github = "/usr/bin/gh", .git = "/usr/bin/git", .install = "/usr/bin/install",
                  .home = "/srv/factory/work/gh", .config = "/srv/factory/work/gh", .blobs = "/srv/factory/blobs", .repository = "someone/clock"},
        .issues = {.github = "/usr/bin/gh", .home = "/srv/factory/work/gh", .config = "/srv/factory/work/gh",
                   .label = list_rows_label, .repository = "someone/clock"},
        .scan = {.scan = "/usr/bin/factory-scan", .key_file = "/srv/secrets/model.key", .blobs = "/srv/factory/blobs"},
        .said = {.said = "/usr/bin/factory-said", .key_file = "/srv/secrets/model.key", .blobs = "/srv/factory/blobs"},
        .disk = {.disk = "/usr/bin/factory-disk", .work = "/srv/factory/work", .roots = ""},
        .publish = {.git = "/usr/bin/git", .hub = "/usr/bin/gh", .blobs = "/srv/factory/blobs",
                    .home = "/srv/factory/work/gh", .config = "/srv/settings/gh", .repository = "someone/clock"},
        .discard = {.remove = "/usr/bin/rm", .work = "/srv/factory/work"},
        .pull = {.program = "/usr/bin/gh", .home = "/srv/factory/work/gh", .config = "/srv/settings/gh", .repository = "someone/clock"}};
    for (uint8_t index = 0; index < CONTAINER_BESIDE; index++) small.beside[index].place = (CONTAINER_SECOND_PLACE + index) & UINT8_MAX;
    return &small;
}

static void t_the_docker_row_comes_from_the_spec(ctest_t *test) {
    factory_programs_spec *spec = small_spec();
    const procd_program *run = &programs.rows[FACTORY_PROGRAM_RUN];
    const procd_template *name = &programs.templates[FACTORY_PROGRAM_RUN][2];
    CHECK(test, factory_programs_build(&programs, spec));
    CHECK_EQ_STR(test, run->name, "docker");
    CHECK_EQ_STR(test, run->path, "/usr/bin/docker");
    CHECK_EQ_U64(test, run->template_count, 20u);
    CHECK(test, run->templates == programs.templates[FACTORY_PROGRAM_RUN]);
    CHECK_EQ_STR(test, programs.templates[FACTORY_PROGRAM_RUN][0].prefix, "run");
    CHECK_EQ_U64(test, programs.templates[FACTORY_PROGRAM_RUN][0].slot, PROCD_SLOT_NONE);
    CHECK_EQ_STR(test, name->prefix, "--name=factory-");
    CHECK(test, name->suffix == NULL);
    CHECK_EQ_U64(test, name->slot, PROCD_SLOT_UINT);
    CHECK_EQ_U64(test, name->source, PROCD_FROM_RUN_ID);
    CHECK_EQ_STR(test, programs.templates[FACTORY_PROGRAM_RUN][19].prefix, "true");
    CHECK(test, !run->untrusted);
    CHECK_EQ_U64(test, run->env_count, 0u);
    CHECK_EQ_U64(test, run->nproc_limit, 0u);
}

static void t_the_kill_row_takes_the_run_id_from_the_request(ctest_t *test) {
    factory_programs_spec *spec = small_spec();
    const procd_program *kill = &programs.rows[FACTORY_PROGRAM_KILL];
    const procd_template *target = &programs.templates[FACTORY_PROGRAM_KILL][2];
    CHECK(test, factory_programs_build(&programs, spec));
    CHECK_EQ_STR(test, kill->name, "docker-kill");
    CHECK_EQ_STR(test, kill->path, "/usr/bin/docker");
    CHECK_EQ_U64(test, kill->template_count, 3u);
    CHECK_EQ_STR(test, programs.templates[FACTORY_PROGRAM_KILL][0].prefix, "kill");
    CHECK_EQ_STR(test, programs.templates[FACTORY_PROGRAM_KILL][1].prefix, "--signal=KILL");
    CHECK_EQ_STR(test, target->prefix, "factory-");
    CHECK_EQ_U64(test, target->slot, PROCD_SLOT_UINT);
    CHECK_EQ_U64(test, target->source, PROCD_FROM_REQUEST);
}

static void t_a_bad_spec_gives_no_rows(ctest_t *test) {
    factory_programs_spec *spec = small_spec();
    spec->container.image = "busybox:latest";
    CHECK(test, !factory_programs_build(&programs, spec));
    spec = small_spec();
    spec->clone.hooks = "hooks";
    CHECK(test, !factory_programs_build(&programs, spec));
    spec = small_spec();
    spec->brief.config = NULL;
    CHECK(test, !factory_programs_build(&programs, spec));
    spec = small_spec();
    CHECK(test, !factory_programs_build(NULL, spec));
    CHECK(test, !factory_programs_build(&programs, NULL));
}

static void t_the_clone_rows_follow_the_container_rows(ctest_t *test) {
    factory_programs_spec *spec = small_spec();
    const procd_program *copy = &programs.rows[FACTORY_PROGRAM_CLONE + CLONE_ROWS_COPY];
    const procd_program *pick = &programs.rows[FACTORY_PROGRAM_CLONE + CLONE_ROWS_SWITCH];
    const procd_program *size = &programs.rows[FACTORY_PROGRAM_CLONE + CLONE_ROWS_SIZE];
    CHECK(test, factory_programs_build(&programs, spec));
    CHECK_EQ_STR(test, copy->name, "git-clone");
    CHECK_EQ_STR(test, copy->path, "/usr/bin/git");
    CHECK_EQ_U64(test, copy->template_count, 9u);
    CHECK_EQ_STR(test, copy->templates[5].prefix, "--config=core.hooksPath=/srv/factory/work/hooks");
    CHECK_EQ_U64(test, copy->templates[5].slot, PROCD_SLOT_NONE);
    CHECK_EQ_U64(test, copy->env_count, CLONE_ROWS_ENV_COUNT);
    CHECK(test, copy->environment == clone_rows_environment);
    CHECK_EQ_STR(test, pick->name, "git-switch");
    CHECK_EQ_U64(test, pick->template_count, 4u);
    CHECK(test, pick->templates[3].prefix == NULL);
    CHECK_EQ_U64(test, pick->templates[3].slot, PROCD_SLOT_IDENT);
    CHECK_EQ_U64(test, pick->templates[3].source, PROCD_FROM_REQUEST);
    CHECK_EQ_STR(test, size->name, "du-size");
    CHECK_EQ_STR(test, size->path, "/usr/bin/du");
    CHECK_EQ_STR(test, programs.rows[FACTORY_PROGRAM_CLONE + CLONE_ROWS_GATE].name, "git-gate");
    CHECK_EQ_STR(test, programs.rows[FACTORY_PROGRAM_CLONE + CLONE_ROWS_APPLY].name, "git-follow");
    CHECK_EQ_U64(test, programs.rows[FACTORY_PROGRAM_CLONE + CLONE_ROWS_APPLY].templates[4].slot, PROCD_SLOT_IDENT);
    CHECK_EQ_STR(test, programs.rows[FACTORY_PROGRAM_CLONE + CLONE_ROWS_APPLY].templates[4].prefix,
                 "/srv/factory/blobs/");
    CHECK_EQ_STR(test, programs.rows[FACTORY_PROGRAM_CLONE + CLONE_ROWS_DIFF].name, "git-follow-diff");
}

static void t_the_brief_rows_follow_the_clone_rows(ctest_t *test) {
    factory_programs_spec *spec = small_spec();
    const procd_program *issue = &programs.rows[FACTORY_PROGRAM_BRIEF + BRIEF_ROWS_ISSUE];
    const procd_program *put = &programs.rows[FACTORY_PROGRAM_BRIEF + BRIEF_ROWS_PUT];
    CHECK(test, factory_programs_build(&programs, spec));
    CHECK_EQ_STR(test, issue->name, "gh-issue");
    CHECK_EQ_STR(test, issue->path, "/usr/bin/gh");
    CHECK_EQ_STR(test, programs.rows[FACTORY_PROGRAM_BRIEF + BRIEF_ROWS_RULES].path, "/usr/bin/git");
    CHECK_EQ_STR(test, put->name, "install-brief");
    CHECK_EQ_STR(test, put->templates[2].prefix, "/srv/factory/blobs/");
    CHECK(test, put->templates == programs.brief.put);
}

static void t_the_issue_list_follows_the_brief(ctest_t *test) {
    factory_programs_spec *spec = small_spec();
    const procd_program *list = &programs.rows[FACTORY_PROGRAM_ISSUES];
    CHECK(test, factory_programs_build(&programs, spec));
    CHECK_EQ_STR(test, list->name, run_issues_program);
    CHECK_EQ_STR(test, list->path, "/usr/bin/gh");
    CHECK(test, list->templates == programs.issues.templates);
    spec->issues.github = NULL;
    CHECK(test, !factory_programs_build(&programs, spec));
}

static const char *const last_names[] = {"docker-harvest", "docker-harvest-again", "docker-harvest-clear",
                                         "docker-agent-clear", "factory-scan", "factory-scan-publish",
                                         "factory-scan-text", "git-remote-ref", "git-apply", "git-commit", "git-push", "gh-pull-find",
                                         "gh-pull-make", "git-diff", "git-fetch", "git-fetched", "rm-run", "rm-cache",
                                         "rm-brief", "rm-publish", "gh-pull", "factory-said", "factory-disk-watch"};

static const char *const all_names[] = {
    "docker", "docker-kill", "git-clone", "git-sparse", "git-switch", "git-unremote", "git-base", "du-size",
    "git-gate", "git-follow", "git-follow-diff", "gh-issue", "git-head", "git-rules", "install-brief", "git-guard", "gh-issues",
    "docker-harvest", "docker-harvest-again", "docker-harvest-clear", "docker-agent-clear", "factory-scan",
    "factory-scan-publish", "factory-scan-text", "git-remote-ref", "git-apply", "git-commit", "git-push", "gh-pull-find",
    "gh-pull-make", "git-diff", "git-fetch", "git-fetched", "rm-run", "rm-cache", "rm-brief", "rm-publish", "gh-pull",
    "factory-said", "factory-disk-watch", "docker-2", "docker-3", "docker-4"};

static void t_the_rows_after_the_agent_are_the_last(ctest_t *test) {
    factory_programs_spec *spec = small_spec();
    uint32_t count = sizeof last_names / sizeof last_names[0];
    uint32_t total = sizeof all_names / sizeof all_names[0];
    CHECK(test, factory_programs_build(&programs, spec));
    CHECK_EQ_U64(test, FACTORY_PROGRAMS, 43u);
    CHECK_EQ_U64(test, total, FACTORY_PROGRAMS);
    CHECK_EQ_U64(test, FACTORY_PROGRAM_HARVEST + count, FACTORY_PROGRAM_SECOND);
    for (uint32_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, programs.rows[FACTORY_PROGRAM_HARVEST + index].name, last_names[index]);
    }
    for (uint32_t index = 0; index < total; index++) {
        CHECK_EQ_STR(test, programs.rows[index].name, all_names[index]);
    }
}

static const container_mount login_mounts[] = {
    {.source = "/srv/factory/work/runs", .target = "/work/repo", .per_run = true},
    {.source = "/srv/factory/work/cache", .target = "/cache", .per_run = true},
    {.source = "/srv/factory/work/briefs", .target = "/work/brief", .per_run = true, .read_only = true},
    {.source = "/srv/factory/login", .target = "/run/factory/agy-login", .read_only = true},
    {.source = "/srv/factory/out/1/box", .target = "/run/factory/out", .read_only = true},
    {.source = "/srv/factory/out/1/box/hosts", .target = "/etc/hosts", .read_only = true}};

static bool row_holds(const procd_program *row, const char *text) {
    for (uint32_t index = 0; index < row->template_count; index++) {
        if (row->templates[index].prefix != NULL && strstr(row->templates[index].prefix, text) != NULL) return true;
    }
    for (uint32_t index = 0; index < row->env_count; index++) {
        if (strstr(row->environment[index], text) != NULL) return true;
    }
    return false;
}

static void t_the_second_row_is_the_first_under_another_name(ctest_t *test) {
    factory_programs_spec *spec = small_spec();
    const procd_program *first = &programs.rows[FACTORY_PROGRAM_RUN];
    static const char *const names[CONTAINER_BESIDE] = {"docker-2", "docker-3", "docker-4"};
    CHECK(test, factory_programs_build(&programs, spec));
    for (uint32_t place = 0; place < CONTAINER_BESIDE; place++) {
        const procd_program *beside = &programs.rows[FACTORY_PROGRAM_SECOND + place];
        CHECK_EQ_STR(test, beside->name, names[place]);
        CHECK_EQ_STR(test, beside->path, first->path);
        CHECK_EQ_U64(test, beside->template_count, first->template_count);
        for (uint32_t index = 0; index < first->template_count; index++) {
            CHECK_EQ_STR(test, beside->templates[index].prefix, first->templates[index].prefix);
            CHECK_EQ_U64(test, beside->templates[index].slot, first->templates[index].slot);
        }
    }
}

static container_mount beside_mounts[CONTAINER_BESIDE][6];

static void login_places(factory_programs_spec *spec) {
    static const char *const outs[CONTAINER_BESIDE] = {"/srv/factory/out/2/box", "/srv/factory/out/3/box", "/srv/factory/out/4/box"};
    static const char *const hosts[CONTAINER_BESIDE] = {"/srv/factory/out/2/box/hosts", "/srv/factory/out/3/box/hosts",
                                                        "/srv/factory/out/4/box/hosts"};
    for (uint32_t index = 0; index < CONTAINER_BESIDE; index++) {
        memcpy(beside_mounts[index], login_mounts, sizeof login_mounts);
        beside_mounts[index][4].source = outs[index];
        beside_mounts[index][5].source = hosts[index];
        spec->beside[index] = spec->container;
        spec->beside[index].mounts = beside_mounts[index];
        spec->beside[index].place = (CONTAINER_SECOND_PLACE + index) & UINT8_MAX;
    }
}

static void t_an_agent_with_a_login_has_its_own_row_in_every_place(ctest_t *test) {
    static const char *const ways[FACTORY_LIVE_RUNS] = {"/srv/factory/out/1/box", "/srv/factory/out/2/box", "/srv/factory/out/3/box",
                                                        "/srv/factory/out/4/box"};
    factory_programs_spec *spec = small_spec();
    spec->container.mounts = login_mounts;
    spec->container.mount_count = 6;
    spec->container.offline = true;
    login_places(spec);
    CHECK(test, factory_programs_build(&programs, spec));
    for (uint32_t row = 0; row < CONTAINER_BESIDE; row++) {
        for (uint32_t way = 0; way < FACTORY_LIVE_RUNS; way++) {
            CHECK(test, row_holds(&programs.rows[FACTORY_PROGRAM_SECOND + row], ways[way]) == (way == row + 1u));
        }
    }
    CHECK(test, row_holds(&programs.rows[FACTORY_PROGRAM_RUN], "--volume=/srv/factory/out/1/box"));
    CHECK(test, !row_holds(&programs.rows[FACTORY_PROGRAM_RUN], "/out/2/box"));
}

static void t_a_second_place_without_its_own_way_out_gives_no_rows(ctest_t *test) {
    factory_programs_spec *spec = small_spec();
    spec->container.mounts = login_mounts;
    spec->container.mount_count = 6;
    spec->container.offline = true;
    for (uint32_t index = 0; index < CONTAINER_BESIDE; index++) {
        login_places(spec);
        CHECK(test, factory_programs_build(&programs, spec));
        spec->beside[index].mounts = login_mounts;
        CHECK(test, !factory_programs_build(&programs, spec));
        login_places(spec);
        spec->beside[index].place = CONTAINER_FIRST_PLACE;
        CHECK(test, !factory_programs_build(&programs, spec));
    }
}


static void t_no_container_row_holds_the_gh_settings(ctest_t *test) {
    factory_programs_spec *spec = small_spec();
    spec->brief.config = "/srv/settings/gh";
    CHECK(test, factory_programs_build(&programs, spec));
    CHECK(test, !row_holds(&programs.rows[FACTORY_PROGRAM_RUN], "settings"));
    CHECK(test, !row_holds(&programs.rows[FACTORY_PROGRAM_KILL], "settings"));
    CHECK(test, !row_holds(&programs.rows[FACTORY_PROGRAM_HARVEST], "settings"));
    for (uint32_t index = 0; index < FACTORY_CONTAINER_PROGRAMS; index++) CHECK(test, !row_holds(&programs.rows[index], "/work/gh"));
    CHECK(test, !row_holds(&programs.rows[FACTORY_PROGRAM_HARVEST], "/work/gh"));
    CHECK(test, row_holds(&programs.rows[FACTORY_PROGRAM_PUBLISH + PUBLISH_ROWS_PUSH], "/srv/settings/gh"));
}

static void t_the_driver_has_room_for_every_helper(ctest_t *test) {
    CHECK_EQ_U64(test, FACTORY_STEPS_AT_ONCE, 17u);
    CHECK_EQ_U64(test, FACTORY_RUN_LIMIT, 21u);
    CHECK_EQ_U64(test, FACTORY_RUN_LIMIT, RUN_KEEP_ACTIVE_MAX + RUN_KEEP_HELPERS_MAX);
    CHECK(test, FACTORY_RUN_LIMIT >= 5);
    CHECK(test, FACTORY_RUN_LIMIT <= PROCD_RUNS_MAX);
}

static void t_the_rows_carry_the_names_the_runs_ask_for(ctest_t *test) {
    CHECK_EQ_STR(test, container_run_program, run_names_docker);
    CHECK_EQ_STR(test, container_kill_program, run_names_docker_kill);
}

CTEST_SUITE("factory_programs",
            {"the_second_row_is_the_first_under_another_name", t_the_second_row_is_the_first_under_another_name},
            {"an_agent_with_a_login_has_its_own_row_in_every_place", t_an_agent_with_a_login_has_its_own_row_in_every_place},
            {"a_second_place_without_its_own_way_out_gives_no_rows",
             t_a_second_place_without_its_own_way_out_gives_no_rows},
            {"the_rows_carry_the_names_the_runs_ask_for", t_the_rows_carry_the_names_the_runs_ask_for},
            {"the_docker_row_comes_from_the_spec", t_the_docker_row_comes_from_the_spec},
            {"the_kill_row_takes_the_run_id_from_the_request", t_the_kill_row_takes_the_run_id_from_the_request},
            {"a_bad_spec_gives_no_rows", t_a_bad_spec_gives_no_rows},
            {"the_clone_rows_follow_the_container_rows", t_the_clone_rows_follow_the_container_rows},
            {"the_brief_rows_follow_the_clone_rows", t_the_brief_rows_follow_the_clone_rows},
            {"the_issue_list_follows_the_brief", t_the_issue_list_follows_the_brief},
            {"the_rows_after_the_agent_are_the_last", t_the_rows_after_the_agent_are_the_last},
            {"no_container_row_holds_the_gh_settings", t_no_container_row_holds_the_gh_settings},
            {"the_driver_has_room_for_every_helper", t_the_driver_has_room_for_every_helper})
