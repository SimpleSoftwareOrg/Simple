#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_programs.h"
#include "apps/factory/projects/projects.h"
#include "apps/factory/root/factory_agent.h"
#include "apps/factory/root/factory_others.h"
#include "ctest/ctest.h"
#include "lib/base/core/str.h"

typedef struct others_word {
    const char *row;
    const char *text;
} others_word;

static const char first_image[] = "first@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
static const char box_image[] = "clockbox@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

static factory_agent agent;
static factory_others others;
static factory_programs programs;
static factory_programs_spec whole;
static projects_list list;

static bool agent_of(const char *image, const char *tools) {
    static const factory_agent_places places = {.runs = "/srv/work/runs", .caches = "/srv/work/cache", .briefs = "/srv/work/briefs"};
    static factory_agent_settings given;
    memset(&given, 0, sizeof given);
    given.image = core_str_from_cstr(image);
    given.toolchains = core_str_from_cstr(tools);
    if (image[0] != 0) {
        given.key = core_str_from_cstr("/srv/secrets/model.key");
        given.scan = core_str_from_cstr("/srv/bin/factory-scan");
        given.opencode_out = core_str_from_cstr("/srv/go");
    }
    return factory_agent_refusal(&agent, &given, &places) == NULL;
}

static const factory_programs_spec others_plain = {
    .clone = {.git = "/usr/bin/git", .usage = "/usr/bin/du", .mirror = "/srv/work/mirror", .hooks = "/srv/work/hooks",
              .gate = "/srv/work/gate-mirror", .blobs = "/srv/blobs"},
    .brief = {.github = "/usr/bin/gh", .git = "/usr/bin/git", .install = "/usr/bin/install", .home = "/srv/work/gh",
              .config = "/srv/gh", .blobs = "/srv/blobs", .repository = "someone/first", .people = "firstman"},
    .issues = {.github = "/usr/bin/gh", .home = "/srv/work/gh", .config = "/srv/gh", .label = "factory",
               .repository = "someone/first"},
    .publish = {.git = "/usr/bin/git", .hub = "/usr/bin/gh", .blobs = "/srv/blobs", .home = "/srv/work/gh", .config = "/srv/gh",
                .repository = "someone/first"},
    .pull = {.program = "/usr/bin/gh", .home = "/srv/work/gh", .config = "/srv/gh", .repository = "someone/first"},
    .discard = {.remove = "/usr/bin/rm", .work = "/srv/work"},
};

static void first_rows(void) {
    whole = others_plain;
    whole.container = factory_agent_spec(&agent);
    for (uint32_t index = 0; index < CONTAINER_BESIDE; index++) whole.beside[index] = factory_agent_beside(&agent, index);
    whole.scan = factory_agent_scan(&agent, "/srv/blobs");
    whole.said = factory_agent_said(&agent, "/srv/blobs");
    whole.disk = factory_agent_disk(&agent, "/srv/work", "");
}

static projects_row *clock_project(uint32_t number) {
    projects_row *row = &list.rows[0];
    memset(&list, 0, sizeof list);
    row->number = number;
    memcpy(row->name, "Clock", sizeof "Clock");
    memcpy(row->repository, "someone/clock", sizeof "someone/clock");
    memcpy(row->branch, "main", sizeof "main");
    memcpy(row->label, "ready", sizeof "ready");
    memcpy(row->people, "ann", sizeof "ann");
    memcpy(row->gate_repository, "someone/gate", sizeof "someone/gate");
    memcpy(row->gate_branch, "main", sizeof "main");
    memcpy(row->tools, "/srv/clock-tools", sizeof "/srv/clock-tools");
    memcpy(row->image, box_image, sizeof box_image);
    list.rows[1].number = PROJECTS_FIRST;
    list.count = 2;
    return row;
}

static bool built_with(const char *image, const char *tools) {
    if (!agent_of(image, tools)) return false;
    first_rows();
    if (!factory_others_specs(&others, &list, &agent, &whole)) return false;
    whole.more = others.specs;
    whole.more_count = others.count;
    return factory_programs_build(&programs, &whole);
}

static const procd_program *row_named(const char *name) {
    for (uint32_t row = 0; row < programs.row_count; row++) {
        if (strcmp(programs.rows[row].name, name) == 0) return &programs.rows[row];
    }
    return NULL;
}

static bool row_says(const char *name, const char *text) {
    const procd_program *row = row_named(name);
    for (uint32_t index = 0; row != NULL && index < row->template_count; index++) {
        const procd_template *word = &row->templates[index];
        if (word->prefix != NULL && strstr(word->prefix, text) != NULL) return true;
        if (word->suffix != NULL && strstr(word->suffix, text) != NULL) return true;
    }
    return false;
}

static bool all_say(const others_word *words, size_t count, bool said) {
    for (size_t index = 0; index < count; index++) {
        if (row_named(words[index].row) == NULL || row_says(words[index].row, words[index].text) != said) return false;
    }
    return true;
}

static void t_another_project_gets_its_own_image_tools_and_mirrors(ctest_t *test) {
    static const others_word own[] = {{"docker-p2", box_image}, {"docker-2-p2", box_image}, {"docker-4-p2", box_image}, {"docker-p2", "/srv/clock-tools"},
                                      {"docker-p2", "/work/repo/gate/toolchains/prefetched"},
                                      {"docker-p2", "/srv/go/1/box/model.key"}, {"docker-p2", "/srv/work/runs"},
                                      {"git-clone-p2", "/srv/work/mirror-p2"}, {"git-gate-p2", "/srv/work/gate-mirror-p2"},
                                      {"gh-issues-p2", "ready"}, {"gh-issues-p2", "someone/clock"},
                                      {"gh-issue-p2", "name:\"clock\""}, {"gh-issue-p2", "[\"ann\"]as$people"},
                                      {"gh-issue", "[\"firstman\"]as$people"}, {"git-remote-ref-p2", "someone/clock"},
                                      {"git-push-p2", "someone/clock"}, {"git-fetch-p2", "someone/clock"},
                                      {"gh-pull-find-p2", "someone/clock"}, {"gh-pull-make-p2", "someone/clock"},
                                      {"gh-pull-p2", "someone/clock"}, {"docker", "/srv/first-tools"}};
    static const others_word foreign[] = {{"docker-p2", "first"}, {"gh-issue-p2", "firstman"}, {"docker-2-p2", "first"},
                                         {"docker-3-p2", "first"}, {"docker", "clock"}, {"docker-p2", "/srv/secrets"}};
    (void)clock_project(2);
    CHECK(test, built_with(first_image, "/srv/first-tools"));
    CHECK(test, all_say(own, sizeof own / sizeof own[0], true));
    CHECK(test, all_say(foreign, sizeof foreign / sizeof foreign[0], false));
}

static void t_a_project_without_gate_or_tools_has_none(ctest_t *test) {
    static const others_word own[] = {{"docker", "toolchains"}, {"git-gate-p3", "HEAD"}};
    static const others_word foreign[] = {{"docker-p3", "toolchains"}, {"git-gate-p3", "gate-mirror"}};
    projects_row *clock = clock_project(3);
    clock->gate_repository[0] = 0;
    clock->gate_branch[0] = 0;
    clock->tools[0] = 0;
    CHECK(test, built_with(first_image, "/srv/first-tools"));
    CHECK(test, all_say(own, 2, true) && all_say(foreign, 2, false));
    CHECK(test, row_named("docker-p2") == NULL);
}

static void t_tools_are_mounted_also_when_the_first_project_has_none(ctest_t *test) {
    (void)clock_project(2);
    CHECK(test, built_with(first_image, ""));
    CHECK(test, row_says("docker-p2", "/srv/clock-tools") && !row_says("docker", "toolchains"));
}

static void t_the_placeholder_stands_for_every_project(ctest_t *test) {
    static const others_word foreign[] = {{"docker-p2", "clockbox"}, {"docker-p2", "toolchains"}};
    (void)clock_project(2);
    CHECK(test, built_with("", ""));
    CHECK(test, row_says("docker-p2", "busybox@sha256:") && all_say(foreign, 2, false));
    CHECK_EQ_STR(test, others.rooms[0].tools, "");
}

CTEST_SUITE("factory_others",
            {"another_project_gets_its_own_image_tools_and_mirrors", t_another_project_gets_its_own_image_tools_and_mirrors},
            {"a_project_without_gate_or_tools_has_none", t_a_project_without_gate_or_tools_has_none},
            {"tools_are_mounted_also_when_the_first_project_has_none", t_tools_are_mounted_also_when_the_first_project_has_none},
            {"the_placeholder_stands_for_every_project", t_the_placeholder_stands_for_every_project})
