#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/factory/container/container_policy.h"
#include "apps/factory/harvest_rows/harvest_rows.h"

static const char image[] = "factory-run@sha256:a5079e1f08463062857aa6c2315f5f1d14308cc4e77a1a23ed0dde9c47c55c8f";
static const char *const agent_command[] = {"factory-agent"};
static const container_mount mounts[] = {
    {.source = "/srv/work/runs", .target = "/work/repo", .per_run = true},
    {.source = "/srv/work/cache", .target = "/cache", .per_run = true},
    {.source = "/srv/key", .target = "/run/factory/model.key", .read_only = true},
    {.source = "/srv/work/briefs", .target = "/work/brief", .per_run = true, .read_only = true},
};

static harvest_rows rows;
static char words[CONTAINER_TEXT_BYTES];

static container_spec run_spec(void) {
    container_spec spec = {.docker = "/usr/bin/docker", .prefix = "factory", .image = image, .env_file = "/srv/agent.env",
                           .command = agent_command, .mounts = mounts, .memory_bytes = UINT64_C(4294967296),
                           .command_count = 1, .mount_count = 4, .cpu_millis = 2000, .pids = 512};
    return spec;
}

static bool holds(size_t len, const char *part) {
    size_t size = strlen(part);
    for (size_t index = 0; index + size <= len; index++) {
        if (memcmp(words + index, part, size) == 0) return true;
    }
    return false;
}

static bool has_no_network(size_t len) {
    return holds(len, "--network=none") && !holds(len, "--network=bridge");
}

static size_t render(void) {
    container_fill fill = {.run_id = 7u};
    return container_render(&rows.list, fill, words, sizeof words);
}

static void t_an_opencode_harvest_has_no_network(ctest_t *test) {
    container_spec spec = run_spec();
    size_t len;
    CHECK(test, !spec.offline && harvest_rows_build(&spec, &rows));
    len = render();
    CHECK(test, has_no_network(len));
    CHECK_EQ_U64(test, container_policy_check_harvest(words, len, 7u), CONTAINER_POLICY_OK);
}

static void t_the_run_seven_is_harvested_without_the_key(ctest_t *test) {
    container_spec spec = run_spec();
    size_t len;
    CHECK(test, harvest_rows_build(&spec, &rows));
    len = render();
    CHECK_EQ_U64(test, container_policy_check_harvest(words, len, 7u), CONTAINER_POLICY_OK);
    CHECK(test, holds(len, "--name=factory-harvest-7"));
    CHECK(test, holds(len, "/srv/work/runs/7:/work/repo"));
    CHECK(test, holds(len, "/srv/work/cache/7:/cache"));
    CHECK(test, holds(len, "/srv/work/briefs/7:/work/brief:ro"));
    CHECK(test, holds(len, "factory-harvest"));
    CHECK(test, !holds(len, "model.key"));
    CHECK(test, !holds(len, "/srv/key"));
    CHECK(test, !holds(len, "agent"));
}

static void t_an_agy_harvest_has_no_network_and_no_login(ctest_t *test) {
    container_spec spec = run_spec();
    container_mount given[] = {mounts[0], mounts[1], mounts[3],
                               {.source = "/srv/login", .target = "/run/factory/agy-login", .read_only = true},
                               {.source = "/srv/out/box", .target = "/run/factory/out", .read_only = true},
                               {.source = "/srv/out/box/hosts", .target = "/etc/hosts", .read_only = true}};
    size_t len;
    spec.mounts = given;
    spec.mount_count = sizeof given / sizeof given[0];
    spec.offline = true;
    CHECK(test, harvest_rows_build(&spec, &rows));
    len = render();
    CHECK_EQ_U64(test, container_policy_check_harvest(words, len, 7u), CONTAINER_POLICY_OK);
    CHECK(test, holds(len, "/srv/work/runs/7:/work/repo"));
    CHECK(test, has_no_network(len));
    CHECK(test, !holds(len, "login") && !holds(len, "/srv/out") && !holds(len, "hosts"));
}

static void t_the_harvest_has_its_own_smaller_memory(ctest_t *test) {
    container_spec spec = run_spec();
    size_t len;
    CHECK(test, harvest_rows_build(&spec, &rows));
    len = render();
    CHECK(test, holds(len, "--memory=2147483648"));
    CHECK(test, holds(len, "--memory-swap=2147483648"));
    CHECK(test, holds(len, "--ulimit=core=0"));
    CHECK(test, !holds(len, "--memory=4294967296"));
    CHECK(test, holds(len, "--cpus=2.000"));
}

static void t_the_row_takes_every_run_id_from_the_request(ctest_t *test) {
    container_spec spec = run_spec();
    uint32_t ids = 0;
    CHECK(test, harvest_rows_build(&spec, &rows));
    CHECK_EQ_MEM(test, rows.row.name, strlen(rows.row.name), "docker-harvest", 14u);
    CHECK_EQ_MEM(test, rows.row.path, strlen(rows.row.path), "/usr/bin/docker", 15u);
    CHECK_EQ_U64(test, rows.row.template_count, rows.list.count - 1u);
    for (uint32_t index = 0; index < rows.row.template_count; index++) {
        CHECK_EQ_U64(test, rows.templates[index].source, PROCD_FROM_REQUEST);
        ids += rows.templates[index].slot == PROCD_SLOT_UINT ? 1u : 0u;
    }
    CHECK_EQ_U64(test, ids, HARVEST_ROWS_IDS);
}

static void t_a_run_without_the_key_mount_works(ctest_t *test) {
    container_spec spec = run_spec();
    container_mount kept[3] = {mounts[0], mounts[1], mounts[3]};
    spec.mounts = kept;
    spec.mount_count = 3;
    CHECK(test, harvest_rows_build(&spec, &rows));
    CHECK_EQ_U64(test, container_policy_check_harvest(words, render(), 7u), CONTAINER_POLICY_OK);
}

static void t_another_count_of_ids_or_a_long_prefix_is_refused(ctest_t *test) {
    container_spec spec = run_spec();
    spec.mount_count = 3;
    CHECK(test, !harvest_rows_build(&spec, &rows));
    CHECK_EQ_U64(test, rows.row.template_count, 0u);
    spec = run_spec();
    spec.prefix = "abcdefghijklmnopqrstuvwxy";
    CHECK(test, !harvest_rows_build(&spec, &rows));
    CHECK(test, !harvest_rows_build(NULL, &rows));
    CHECK(test, !harvest_rows_build(&spec, NULL));
}

static void t_the_second_harvest_and_the_removal_are_named_by_the_run(ctest_t *test) {
    container_spec spec = run_spec();
    CHECK(test, harvest_rows_build(&spec, &rows));
    CHECK_EQ_STR(test, rows.again.name, "docker-harvest-again");
    CHECK_EQ_U64(test, rows.again.template_count, rows.row.template_count);
    CHECK_EQ_STR(test, rows.again_templates[3].prefix, "--name=factory-harvest-");
    CHECK_EQ_STR(test, rows.again_templates[3].suffix, "-2");
    CHECK_EQ_STR(test, rows.clear.name, "docker-harvest-clear");
    CHECK_EQ_U64(test, rows.clear.template_count, HARVEST_ROWS_CLEAR_BOTH);
    CHECK_EQ_STR(test, rows.clear_templates[0].prefix, "rm");
    CHECK_EQ_STR(test, rows.clear_templates[1].prefix, "-f");
    CHECK_EQ_STR(test, rows.clear_templates[2].prefix, "factory-harvest-");
    CHECK_EQ_U64(test, rows.clear_templates[2].slot, PROCD_SLOT_UINT);
    CHECK_EQ_STR(test, rows.clear_templates[3].prefix, "factory-harvest-");
    CHECK_EQ_STR(test, rows.clear_templates[3].suffix, "-2");
    CHECK_EQ_U64(test, rows.clear_templates[3].slot, PROCD_SLOT_UINT);
}

static void t_the_container_of_a_run_is_removed_by_its_name(ctest_t *test) {
    container_spec spec = run_spec();
    CHECK(test, harvest_rows_build(&spec, &rows));
    CHECK_EQ_STR(test, rows.agent_clear.name, "docker-agent-clear");
    CHECK_EQ_U64(test, rows.agent_clear.template_count, HARVEST_ROWS_CLEAR);
    CHECK_EQ_STR(test, rows.agent_templates[0].prefix, "rm");
    CHECK_EQ_STR(test, rows.agent_templates[1].prefix, "-f");
    CHECK_EQ_STR(test, rows.agent_templates[2].prefix, "factory-");
    CHECK_EQ_U64(test, rows.agent_templates[2].slot, PROCD_SLOT_UINT);
}

CTEST_SUITE("harvest_rows",
            {"the_second_harvest_and_the_removal_are_named_by_the_run", t_the_second_harvest_and_the_removal_are_named_by_the_run},
            {"the_run_seven_is_harvested_without_the_key", t_the_run_seven_is_harvested_without_the_key},
            {"an_opencode_harvest_has_no_network", t_an_opencode_harvest_has_no_network},
            {"an_agy_harvest_has_no_network_and_no_login", t_an_agy_harvest_has_no_network_and_no_login},
            {"the_row_takes_every_run_id_from_the_request", t_the_row_takes_every_run_id_from_the_request},
            {"the_harvest_has_its_own_smaller_memory", t_the_harvest_has_its_own_smaller_memory},
            {"the_container_of_a_run_is_removed_by_its_name", t_the_container_of_a_run_is_removed_by_its_name},
            {"a_run_without_the_key_mount_works", t_a_run_without_the_key_mount_works},
            {"another_count_of_ids_or_a_long_prefix_is_refused", t_another_count_of_ids_or_a_long_prefix_is_refused})
