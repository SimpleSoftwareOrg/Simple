#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/factory/container/container.h"
#include "apps/factory/container/container_policy.h"

enum { RUNS = 4, LIMITS = 2, MASKS = 32, BYTES = CONTAINER_TEXT_BYTES + CONTAINER_PIECES_MAX * CONTAINER_DIGITS_MAX };

static const char image[] = "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c";
static const char *const five[CONTAINER_WORDS_MAX] = {"agent-harness", "task.json", "a;b|c", "x", "y"};
static const container_mount places[CONTAINER_MOUNTS_MAX] = {
    {.source = "/data/factory/runs", .target = "/work/repo", .per_run = true},
    {.source = "/data/factory/cache", .target = "/cache", .per_run = true},
    {.source = "/data/factory/toolchains/29b32a9501b3cfc9", .target = "/work/repo/gate/toolchains/prefetched", .read_only = true},
    {.source = "/data/factory/secrets/model.key", .target = "/run/factory/model.key", .read_only = true},
    {.source = "/data/factory/briefs", .target = "/work/brief", .per_run = true, .read_only = true},
};
static const uint64_t run_ids[RUNS] = {0u, 1u, 42u, UINT64_MAX};
static container_list list;
static char text[BYTES];
static container_mount chosen[CONTAINER_MOUNTS_MAX];

static container_spec spec_of(uint32_t mask, uint32_t words, bool env, bool large) {
    uint32_t count = 0;
    container_spec spec = {.docker = "/usr/bin/docker", .prefix = "factory", .image = image, .command = five,
                           .mounts = chosen, .command_count = words};
    for (uint32_t index = 0; index < CONTAINER_MOUNTS_MAX; index++) {
        if ((mask >> index & 1u) != 0u) chosen[count++] = places[index];
    }
    spec.mount_count = count;
    spec.env_file = env ? "/data/factory/agent.env" : NULL;
    spec.memory_bytes = large ? UINT64_MAX : CONTAINER_MEMORY_MIN;
    spec.cpu_millis = large ? CONTAINER_CPU_MILLIS_MAX : 1u;
    spec.pids = large ? CONTAINER_PIDS_MAX : 1u;
    return spec;
}

static uint32_t passing_lists(container_spec spec) {
    uint32_t passed = 0;
    if (!container_run_list(&spec, &list)) return 0;
    for (uint32_t index = 0; index < RUNS; index++) {
        size_t len = container_render(&list, (container_fill){.run_id = run_ids[index]}, text, sizeof text);
        passed += container_policy_check(text, len, run_ids[index]) == CONTAINER_POLICY_OK ? 1u : 0u;
    }
    return passed;
}

static bool builds_with(container_mount mount) {
    container_spec spec = spec_of(0u, 1u, false, false);
    chosen[0] = mount;
    spec.mount_count = 1;
    return container_run_list(&spec, &list);
}

static void t_every_built_list_passes_the_policy(ctest_t *test) {
    uint32_t specs = 0;
    uint32_t passed = 0;
    for (uint32_t mask = 0; mask < MASKS; mask++) {
        for (uint32_t words = 1; words <= CONTAINER_WORDS_MAX; words++) {
            for (uint32_t large = 0; large < LIMITS; large++) {
                passed += passing_lists(spec_of(mask, words, false, large != 0u));
                passed += passing_lists(spec_of(mask, words, true, large != 0u));
                specs += 2u;
            }
        }
    }
    CHECK_EQ_U64(test, specs, 640u);
    CHECK_EQ_U64(test, passed, 2560u);
}

static void t_each_forbidden_mount_is_refused(ctest_t *test) {
    static const container_mount bad[] = {
        {"/", "/work/repo", true, false}, {"/home/agent", "/work/repo", true, false}, {"/root", "/work/repo", true, false},
        {"/home", "/cache", true, false}, {"/run", "/work/repo", true, false}, {"/var/run", "/work/repo", true, false},
        {"/var/lib/docker", "/cache", true, false}, {"/etc", "/work/repo", true, false}, {"/proc", "/cache", true, false},
        {"/var/run/docker.sock", "/work/repo/gate/toolchains/prefetched", false, true},
        {"/run/docker.sock", "/work/repo/gate/toolchains/prefetched", false, true},
        {"/run/containerd/containerd.sock", "/work/repo/gate/toolchains/prefetched", false, true},
        {"/data/factory/docker.sock", "/work/repo/gate/toolchains/prefetched", false, true},
        {"/data/factory/runs", "/work/repo", false, false}, {"/data/factory/runs", "/work", true, false},
        {"/data/factory/runs", "/etc", true, false}, {"/data/factory/cache", "/cache", true, true},
        {"/data/factory/toolchains", "/work/repo/gate/toolchains/prefetched", false, false},
        {"/data/factory/secrets/model.key", "/run/factory/model.key", false, false},
        {"/home/agent/model.key", "/run/factory/model.key", false, true},
        {"/data/factory/briefs", "/work/brief", true, false}, {"/data/factory/briefs", "/work/brief", false, true}};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !builds_with(bad[index]));
        CHECK_EQ_U64(test, list.count, 0u);
    }
    CHECK(test, builds_with(places[0]));
    CHECK(test, builds_with(places[2]));
    CHECK(test, builds_with(places[3]));
    CHECK(test, builds_with(places[4]));
}

CTEST_SUITE("container_mounts",
            {"every_built_list_passes_the_policy", t_every_built_list_passes_the_policy},
            {"each_forbidden_mount_is_refused", t_each_forbidden_mount_is_refused})
