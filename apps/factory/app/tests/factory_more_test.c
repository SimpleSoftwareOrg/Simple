#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_programs.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

enum { MORE_TEXT_BYTES = 65536, MORE_HEX = 2 * SHA256_BYTES };

static const char *const more_true[] = {"true"};
static const container_mount more_mounts[] = {
    {.source = "/srv/factory/work/runs", .target = "/work/repo", .per_run = true},
    {.source = "/srv/factory/work/cache", .target = "/cache", .per_run = true},
    {.source = "/srv/factory/work/briefs", .target = "/work/brief", .per_run = true, .read_only = true}};
static const char more_rows_of_before[] = "631aaadfebfac5ef3cbf0a09d8b6ee4ee2f7918d15dd7217836ea90f232e4fce";

static factory_programs more_programs;
static char more_text[MORE_TEXT_BYTES];
static size_t more_used;

static const factory_project_spec *project_of(uint32_t number, const char *repository, const char *image) {
    container_spec box = {.docker = "/usr/bin/docker", .prefix = "factory", .image = image, .command = more_true,
                          .mounts = more_mounts, .mount_count = 3, .memory_bytes = 67108864u, .command_count = 1,
                          .cpu_millis = 1000, .pids = 64};
    static factory_project_spec spec;
    spec = (factory_project_spec){
        .container = box,
        .beside = {box, box, box},
        .clone = {.git = "/usr/bin/git", .usage = "/usr/bin/du", .mirror = "/srv/factory/work/mirror",
                  .hooks = "/srv/factory/work/hooks", .gate = "/srv/factory/work/gate-mirror", .blobs = "/srv/factory/blobs"},
        .brief = {.github = "/usr/bin/gh", .git = "/usr/bin/git", .install = "/usr/bin/install", .home = "/srv/factory/work/gh",
                  .config = "/srv/settings/gh", .blobs = "/srv/factory/blobs", .repository = repository},
        .issues = {.github = "/usr/bin/gh", .home = "/srv/factory/work/gh", .config = "/srv/settings/gh", .label = "factory",
                   .repository = repository},
        .publish = {.git = "/usr/bin/git", .hub = "/usr/bin/gh", .blobs = "/srv/factory/blobs", .home = "/srv/factory/work/gh",
                    .config = "/srv/settings/gh", .repository = repository},
        .pull = {.program = "/usr/bin/gh", .home = "/srv/factory/work/gh", .config = "/srv/settings/gh", .repository = repository},
        .number = number};
    for (uint8_t index = 0; index < CONTAINER_BESIDE; index++) spec.beside[index].place = (CONTAINER_SECOND_PLACE + index) & UINT8_MAX;
    return &spec;
}

static const factory_project_spec *first_project(void) {
    return project_of(1, "SimpleSoftwareOrg/jui",
                      "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c");
}

static const factory_project_spec *second_project(uint32_t number) {
    static factory_project_spec spec;
    spec = *project_of(number, "someone/clock",
                                           "clockbox@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    spec.clone.mirror = "/srv/factory/work/clock-mirror";
    spec.clone.gate = "/srv/factory/work/clock-gate";
    return &spec;
}

static const factory_programs_spec *whole_spec(const factory_project_spec *more, uint32_t count) {
    static const factory_programs_spec shared = {
        .scan = {.scan = "/usr/bin/factory-scan", .key_file = "/srv/secrets/model.key", .blobs = "/srv/factory/blobs"},
        .said = {.said = "/usr/bin/factory-said", .key_file = "/srv/secrets/model.key", .blobs = "/srv/factory/blobs"},
        .disk = {.disk = "/usr/bin/factory-disk", .work = "/srv/factory/work", .roots = ""},
        .discard = {.remove = "/usr/bin/rm", .work = "/srv/factory/work"}};
    static factory_programs_spec spec;
    const factory_project_spec *first = first_project();
    spec = shared;
    spec.container = first->container;
    for (uint32_t index = 0; index < CONTAINER_BESIDE; index++) spec.beside[index] = first->beside[index];
    spec.clone = first->clone;
    spec.brief = first->brief;
    spec.issues = first->issues;
    spec.publish = first->publish;
    spec.pull = first->pull;
    spec.more = more;
    spec.more_count = count;
    return &spec;
}

static void put_text(const char *text) {
    size_t len = text == NULL ? 0u : strlen(text);
    if (more_used + len + 2u > sizeof more_text) return;
    if (len > 0u) memcpy(more_text + more_used, text, len);
    more_used += len;
    more_text[more_used] = text == NULL ? '~' : '\n';
    more_used++;
}

static void put_digit(uint64_t value) {
    static const char *const digits[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
    put_text(digits[value % 10u]);
    if (value >= 10u) put_digit(value / 10u);
}

static void put_whole_row(const procd_program *row) {
    put_text(row->name);
    put_text(row->path);
    for (uint32_t index = 0; index < row->template_count; index++) {
        put_text(row->templates[index].prefix);
        put_text(row->templates[index].suffix);
        put_digit(row->templates[index].slot);
        put_digit(row->templates[index].source);
    }
    for (uint32_t index = 0; index < row->env_count; index++) put_text(row->environment[index]);
    put_digit(row->nproc_limit);
    put_digit(row->cpu_default_ms);
    put_digit(row->mem_default_bytes);
    put_digit(row->untrusted);
}

static const char *rows_digest(void) {
    static const char letters[] = "0123456789abcdef";
    static char hex[MORE_HEX + 1];
    uint8_t digest[SHA256_BYTES];
    more_used = 0;
    for (uint32_t row = 0; row <= FACTORY_PROGRAM_SECOND; row++) put_whole_row(&more_programs.rows[row]);
    (void)sha256_of(more_text, more_used, digest);
    for (size_t index = 0; index < sizeof digest; index++) {
        hex[2u * index] = letters[digest[index] >> 4];
        hex[2u * index + 1u] = letters[digest[index] & 15u];
    }
    return hex;
}

static void t_the_rows_of_the_first_project_are_those_of_before(ctest_t *test) {
    static factory_programs_spec spec;
    static factory_project_spec more;
    more = *second_project(2);
    spec = *whole_spec(NULL, 0);
    CHECK(test, factory_programs_build(&more_programs, &spec));
    CHECK_EQ_U64(test, more_programs.row_count, FACTORY_PROGRAMS);
    CHECK_EQ_STR(test, rows_digest(), more_rows_of_before);
    CHECK(test, more_used + 2u < sizeof more_text);
    spec = *whole_spec(&more, 1);
    CHECK(test, factory_programs_build(&more_programs, &spec));
    CHECK_EQ_STR(test, rows_digest(), more_rows_of_before);
}

static bool row_says(const procd_program *row, const char *text) {
    more_used = 0;
    put_whole_row(row);
    more_text[more_used] = '\0';
    return strstr(more_text, text) != NULL;
}

static void check_foreign(ctest_t *test, uint32_t row, const char *const *words) {
    for (size_t word = 0; words[word] != NULL; word++) CHECK(test, !row_says(&more_programs.rows[row], words[word]));
}

static void t_a_row_names_only_what_belongs_to_its_project(ctest_t *test) {
    static const char *const first_words[] = {"jui", "SimpleSoftwareOrg", "work/mirror", "gate-mirror", "busybox", NULL};
    static const char *const second_words[] = {"someone", "clock", NULL};
    static const char *const own_words[PROJECT_ROWS_OWN] = {
        "clockbox@sha256:0123", "clockbox@sha256:0123", "clockbox@sha256:0123", "clockbox@sha256:0123",
        "/srv/factory/work/clock-mirror", "/srv/factory/work/clock-gate", "owner:\"someone\",name:\"clock\"", "someone/clock",
        "https://github.com/someone/clock.git", "https://github.com/someone/clock.git", "https://github.com/someone/clock.git",
        "repos/someone/clock/pulls", "repos/someone/clock/pulls", "someone/clock", "clockbox@sha256:0123", "clockbox@sha256:0123"};
    static factory_programs_spec spec;
    static factory_project_spec more;
    more = *second_project(2);
    spec = *whole_spec(&more, 1);
    CHECK(test, factory_programs_build(&more_programs, &spec));
    CHECK_EQ_U64(test, more_programs.row_count, FACTORY_PROGRAMS + PROJECT_ROWS_OWN);
    for (uint32_t row = 0; row < more_programs.row_count; row++) {
        check_foreign(test, row, row < FACTORY_PROGRAMS ? second_words : first_words);
    }
    for (uint32_t own = 0; own < PROJECT_ROWS_OWN; own++) {
        CHECK(test, row_says(&more_programs.rows[FACTORY_PROGRAMS + own], own_words[own]));
    }
}

static const procd_program *row_named(const char *name) {
    for (uint32_t row = 0; row < more_programs.row_count; row++) {
        if (strcmp(more_programs.rows[row].name, name) == 0) return &more_programs.rows[row];
    }
    return NULL;
}

static void t_every_row_with_an_address_has_a_name_for_each_project(ctest_t *test) {
    static const char *const words[] = {"jui", "work/mirror", "gate-mirror", "busybox"};
    static factory_programs_spec spec;
    static const uint32_t numbers[FACTORY_PROJECTS_MORE] = {2, 7, 9, 999};
    static char name[PROJECT_ROWS_NAME_BYTES];
    static factory_project_spec more[FACTORY_PROJECTS_MORE];
    for (uint32_t place = 0; place < FACTORY_PROJECTS_MORE; place++) more[place] = *second_project(numbers[place]);
    spec = *whole_spec(more, FACTORY_PROJECTS_MORE);
    CHECK(test, factory_programs_build(&more_programs, &spec));
    CHECK_EQ_U64(test, more_programs.row_count, FACTORY_PROGRAMS_MOST);
    for (uint32_t row = 0; row < FACTORY_PROGRAMS; row++) {
        const char *plain = more_programs.rows[row].name;
        bool addressed = false;
        for (size_t word = 0; word < 4u; word++) addressed = addressed || row_says(&more_programs.rows[row], words[word]);
        CHECK(test, project_rows_name(plain, 999, name, sizeof name) && row_named(name) != NULL);
        CHECK(test, addressed == (strcmp(plain, name) != 0));
    }
}

static void t_a_project_that_is_not_whole_gives_no_rows(ctest_t *test) {
    static factory_programs_spec spec;
    static factory_project_spec more;
    more = *second_project(1);
    spec = *whole_spec(&more, 1);
    CHECK(test, !factory_programs_build(&more_programs, &spec));
    more = *second_project(2);
    spec.more_count = FACTORY_PROJECTS_MORE + 1;
    CHECK(test, !factory_programs_build(&more_programs, &spec));
    spec.more_count = 1;
    more.pull.repository = NULL;
    CHECK(test, !factory_programs_build(&more_programs, &spec));
    more = *second_project(2);
    more.container.image = "clockbox:latest";
    CHECK(test, !factory_programs_build(&more_programs, &spec));
    more = *second_project(2);
    more.beside[1].place = CONTAINER_LAST_PLACE;
    CHECK(test, !factory_programs_build(&more_programs, &spec));
    more = *second_project(2);
    more.clone.gate = NULL;
    CHECK(test, factory_programs_build(&more_programs, &spec));
    CHECK(test, row_says(row_named("git-gate-p2"), "rev-parse"));
    spec.more = NULL;
    CHECK(test, !factory_programs_build(&more_programs, &spec));
}

CTEST_SUITE("factory_more",
            {"the_rows_of_the_first_project_are_those_of_before", t_the_rows_of_the_first_project_are_those_of_before},
            {"a_row_names_only_what_belongs_to_its_project", t_a_row_names_only_what_belongs_to_its_project},
            {"every_row_with_an_address_has_a_name_for_each_project", t_every_row_with_an_address_has_a_name_for_each_project},
            {"a_project_that_is_not_whole_gives_no_rows", t_a_project_that_is_not_whole_gives_no_rows})
