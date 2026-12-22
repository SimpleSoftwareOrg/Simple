#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/factory/container/container.h"

static const char image[] = "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c";
static const char *const words[] = {"agent-harness", "task.json"};
static const container_mount mounts[] = {
    {.source = "/data/factory/runs", .target = "/work", .per_run = true},
    {.source = "/data/factory/cache", .target = "/cache", .read_only = true},
};

static const char *const bad_images[] = {
    "busybox:latest",
    "busybox",
    "-busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c",
    "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529",
    "busybox@sha256:D08C8FA1BD2FF48A2E28BAB531D5076EDF66EED42730A526557206210EBE529C",
    "busybox@sha512:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c",
    "busy box@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c",
    "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c0",
    "Busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c",
    "localhost:5000/busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c",
};

static const char *const bad_paths[] = {
    "docker",
    "/",
    "/usr/bin/",
    "/usr//bin/docker",
    "/usr/./bin/docker",
    "/usr/../bin/docker",
    "/usr/bin/docker:x",
    "/usr/bin/doc ker",
    "/usr/bin/docker,x",
    "/usr/bin/\ndocker",
    "-usr/bin/docker",
};

static container_spec base_spec(void) {
    container_spec spec = {.docker = "/usr/bin/docker", .prefix = "factory", .image = image,
                           .env_file = "/data/factory/agent.env", .command = words, .mounts = mounts,
                           .memory_bytes = UINT64_C(4294967296), .command_count = 2, .mount_count = 2,
                           .cpu_millis = 1500, .pids = 256};
    return spec;
}

static bool with_image(const char *text) {
    container_spec spec = base_spec();
    spec.image = text;
    return container_spec_ok(&spec);
}

static bool with_docker(const char *text) {
    container_spec spec = base_spec();
    spec.docker = text;
    return container_spec_ok(&spec);
}

static bool with_word(const char *text) {
    const char *one[1] = {text};
    container_spec spec = base_spec();
    spec.command = one;
    spec.command_count = 1;
    return container_spec_ok(&spec);
}

static bool with_mount(const char *source, const char *target) {
    container_mount mount = {.source = source, .target = target};
    container_spec spec = base_spec();
    spec.mounts = &mount;
    spec.mount_count = 1;
    return container_spec_ok(&spec);
}

static void t_a_valid_spec_is_accepted(ctest_t *test) {
    container_spec spec = base_spec();
    CHECK(test, container_spec_ok(&spec));
    spec.env_file = NULL;
    spec.mounts = NULL;
    spec.mount_count = 0;
    CHECK(test, container_spec_ok(&spec));
    spec.prefix = "factory-1.a_b";
    CHECK(test, container_spec_ok(&spec));
    CHECK(test, with_image("ghcr.io/simple_org/agent-1@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c"));
    CHECK(test, with_docker("/usr/local/bin/docker-2.0_x"));
    CHECK(test, with_word("a;b|c$(x)`y`"));
}

static void t_the_image_must_be_pinned_by_digest(ctest_t *test) {
    for (size_t index = 0; index < sizeof bad_images / sizeof bad_images[0]; index++) {
        CHECK(test, !with_image(bad_images[index]));
    }
    CHECK(test, !with_image(NULL));
}

static void t_a_value_starting_with_a_dash_is_refused(ctest_t *test) {
    container_spec spec = base_spec();
    CHECK(test, !with_word("-c"));
    CHECK(test, !with_word("--privileged"));
    CHECK(test, !with_docker("-usr/bin/docker"));
    CHECK(test, !with_mount("-data", "/work"));
    CHECK(test, !with_mount("/data", "-work"));
    spec.prefix = "-factory";
    CHECK(test, !container_spec_ok(&spec));
    spec = base_spec();
    spec.env_file = "--env-file";
    CHECK(test, !container_spec_ok(&spec));
}

static void t_paths_are_absolute_and_plain(ctest_t *test) {
    static char longest[CONTAINER_PATH_MAX + 2];
    for (size_t index = 0; index < sizeof bad_paths / sizeof bad_paths[0]; index++) {
        CHECK(test, !with_docker(bad_paths[index]));
    }
    memset(longest, 'a', CONTAINER_PATH_MAX + 1);
    longest[0] = '/';
    longest[CONTAINER_PATH_MAX + 1] = '\0';
    CHECK(test, !with_docker(longest));
    longest[CONTAINER_PATH_MAX] = '\0';
    CHECK(test, with_docker(longest));
    CHECK(test, !with_mount("/data/runs", "work"));
    CHECK(test, with_mount("/data/runs", "/A/b-c"));
}

static void t_limits_are_checked(ctest_t *test) {
    container_spec spec = base_spec();
    spec.memory_bytes = CONTAINER_MEMORY_MIN - 1;
    CHECK(test, !container_spec_ok(&spec));
    spec.memory_bytes = CONTAINER_MEMORY_MIN;
    CHECK(test, container_spec_ok(&spec));
    spec.cpu_millis = 0;
    CHECK(test, !container_spec_ok(&spec));
    spec.cpu_millis = CONTAINER_CPU_MILLIS_MAX + 1u;
    CHECK(test, !container_spec_ok(&spec));
    spec = base_spec();
    spec.pids = 0;
    CHECK(test, !container_spec_ok(&spec));
    spec.pids = CONTAINER_PIDS_MAX + 1u;
    CHECK(test, !container_spec_ok(&spec));
}

static void t_counts_are_checked(ctest_t *test) {
    container_spec spec = base_spec();
    spec.command_count = 0;
    CHECK(test, !container_spec_ok(&spec));
    spec.command_count = CONTAINER_WORDS_MAX + 1u;
    CHECK(test, !container_spec_ok(&spec));
    spec = base_spec();
    spec.mount_count = CONTAINER_MOUNTS_MAX + 1u;
    CHECK(test, !container_spec_ok(&spec));
    spec.mount_count = 1;
    spec.mounts = NULL;
    CHECK(test, !container_spec_ok(&spec));
    spec = base_spec();
    spec.command = NULL;
    CHECK(test, !container_spec_ok(&spec));
    CHECK(test, !container_spec_ok(NULL));
}

static void t_command_words_are_printable_and_bounded(ctest_t *test) {
    static char longest[CONTAINER_WORD_MAX + 2];
    CHECK(test, !with_word("a b"));
    CHECK(test, !with_word("a\tb"));
    CHECK(test, !with_word("a\x7f"));
    CHECK(test, !with_word(""));
    CHECK(test, !with_word(NULL));
    memset(longest, 'w', CONTAINER_WORD_MAX + 1);
    longest[CONTAINER_WORD_MAX + 1] = '\0';
    CHECK(test, !with_word(longest));
    longest[CONTAINER_WORD_MAX] = '\0';
    CHECK(test, with_word(longest));
}

CTEST_SUITE("container_check",
            {"a_valid_spec_is_accepted", t_a_valid_spec_is_accepted},
            {"the_image_must_be_pinned_by_digest", t_the_image_must_be_pinned_by_digest},
            {"a_value_starting_with_a_dash_is_refused", t_a_value_starting_with_a_dash_is_refused},
            {"paths_are_absolute_and_plain", t_paths_are_absolute_and_plain},
            {"limits_are_checked", t_limits_are_checked},
            {"counts_are_checked", t_counts_are_checked},
            {"command_words_are_printable_and_bounded", t_command_words_are_printable_and_bounded})
