#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/factory/container/container.h"

enum { WITH_KEY = 5 };

static const char image[] = "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c";
static const char *const words[] = {"agent-harness", "task.json"};
static const char *const true_word[] = {"true"};
static const container_mount mounts[] = {
    {.source = "/srv/factory/runs", .target = "/work/repo", .per_run = true},
    {.source = "/srv/factory/cache", .target = "/cache", .per_run = true},
};

static const char expected_full[] =
    "/usr/bin/docker\0" "run\0" "--init\0" "--name=factory-42\0" "--user=1000:1000\0" "--cap-drop=ALL\0"
    "--security-opt=no-new-privileges\0" "--read-only\0" "--tmpfs=/tmp:rw,nosuid,nodev,size=1073741824\0"
    "--network=bridge\0" "--env=HOME=/tmp/home\0" "--env-file=/srv/factory/agent.env\0"
    "--volume=/srv/factory/runs/42:/work/repo\0" "--volume=/srv/factory/cache/42:/cache\0" "--memory=4294967296\0" "--memory-swap=4294967296\0"
    "--ulimit=core=0\0"
    "--cpus=1.500\0" "--pids-limit=256\0"
    "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c\0" "agent-harness\0" "task.json\0";

static const char expected_small[] =
    "/usr/bin/docker\0" "run\0" "--init\0" "--name=factory-7\0" "--user=1000:1000\0" "--cap-drop=ALL\0"
    "--security-opt=no-new-privileges\0" "--read-only\0" "--tmpfs=/tmp:rw,nosuid,nodev,size=1073741824\0"
    "--network=bridge\0" "--env=HOME=/tmp/home\0" "--memory=6291456\0" "--memory-swap=6291456\0"
    "--ulimit=core=0\0" "--cpus=0.001\0" "--pids-limit=1\0"
    "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c\0" "true\0";

static const char expected_largest_id[] =
    "/usr/bin/docker\0" "run\0" "--init\0" "--name=factory-18446744073709551615\0" "--user=1000:1000\0"
    "--cap-drop=ALL\0" "--security-opt=no-new-privileges\0" "--read-only\0"
    "--tmpfs=/tmp:rw,nosuid,nodev,size=1073741824\0" "--network=bridge\0" "--env=HOME=/tmp/home\0" "--memory=6291456\0" "--memory-swap=6291456\0"
    "--ulimit=core=0\0"
    "--cpus=0.001\0" "--pids-limit=1\0"
    "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c\0" "true\0";

static const container_mount login_mounts[] = {
    {.source = "/srv/factory/secrets/login", .target = "/run/factory/agy-login", .read_only = true},
    {.source = "/srv/factory/out/1/box", .target = "/run/factory/out", .read_only = true},
    {.source = "/srv/factory/out/1/box/hosts", .target = "/etc/hosts", .read_only = true},
};

static const char expected_login[] =
    "/usr/bin/docker\0" "run\0" "--init\0" "--name=factory-7\0" "--user=1000:1000\0" "--cap-drop=ALL\0"
    "--security-opt=no-new-privileges\0" "--read-only\0" "--tmpfs=/tmp:rw,nosuid,nodev,size=1073741824\0"
    "--network=none\0" "--env=HOME=/tmp/home\0" "--volume=/srv/factory/secrets/login:/run/factory/agy-login:ro\0"
    "--volume=/srv/factory/out/1/box:/run/factory/out:ro\0" "--volume=/srv/factory/out/1/box/hosts:/etc/hosts:ro\0"
    "--tmpfs=/run/factory/tmp:rw,exec,nosuid,nodev,size=2147483648,mode=1777\0" "--memory=6291456\0" "--memory-swap=6291456\0"
    "--ulimit=core=0\0" "--cpus=0.001\0"
    "--pids-limit=1\0" "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c\0" "true\0";

static const char expected_harvest[] =
    "/usr/bin/docker\0" "run\0" "--rm\0" "--init\0" "--name=factory-7\0" "--user=1000:1000\0" "--cap-drop=ALL\0"
    "--security-opt=no-new-privileges\0" "--read-only\0" "--tmpfs=/tmp:rw,nosuid,nodev,size=1073741824\0"
    "--network=none\0" "--env=HOME=/tmp/home\0" "--memory=6291456\0" "--memory-swap=6291456\0"
    "--ulimit=core=0\0" "--cpus=0.001\0" "--pids-limit=1\0"
    "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c\0" "true\0";

static const char expected_kill[] = "/usr/bin/docker\0" "kill\0" "--signal=KILL\0" "factory-42\0";

static container_list list;
static char text[CONTAINER_TEXT_BYTES];
static char big_docker[CONTAINER_PATH_MAX + 1];
static char big_env[CONTAINER_PATH_MAX + 1];
static char big_source[CONTAINER_PATH_MAX + 1];
static char big_target[CONTAINER_PATH_MAX + 1];
static char big_way[CONTAINER_PATH_MAX + 1];
static char big_hosts[CONTAINER_PATH_MAX + 1];
static char big_prefix[CONTAINER_PREFIX_MAX + 1];
static char big_image[CONTAINER_IMAGE_MAX + 1];
static char big_word[CONTAINER_WORD_MAX + 1];

static container_spec base_spec(void) {
    container_spec spec = {.docker = "/usr/bin/docker", .prefix = "factory", .image = image,
                           .env_file = "/srv/factory/agent.env", .command = words, .mounts = mounts,
                           .memory_bytes = UINT64_C(4294967296), .command_count = 2, .mount_count = 2,
                           .cpu_millis = 1500, .pids = 256};
    return spec;
}

static container_spec small_spec(void) {
    container_spec spec = {.docker = "/usr/bin/docker", .prefix = "factory", .image = image, .command = true_word,
                           .memory_bytes = CONTAINER_MEMORY_MIN, .command_count = 1, .cpu_millis = 1, .pids = 1};
    return spec;
}

static bool renders(container_fill fill, const char *expected, size_t len) {
    size_t used = container_render(&list, fill, text, sizeof text);
    return used == len && memcmp(text, expected, len) == 0;
}

static void fill_path(char *path) {
    memset(path, 'a', CONTAINER_PATH_MAX);
    path[0] = '/';
    path[CONTAINER_PATH_MAX] = '\0';
}

static void fill_largest(void) {
    fill_path(big_docker);
    fill_path(big_env);
    fill_path(big_source);
    fill_path(big_target);
    fill_path(big_hosts);
    memcpy(big_hosts + CONTAINER_PATH_MAX - strlen("/1/box/hosts"), "/1/box/hosts", sizeof "/1/box/hosts");
    memcpy(big_way, big_hosts, CONTAINER_PATH_MAX - strlen("/hosts"));
    memset(big_prefix, 'p', CONTAINER_PREFIX_MAX);
    memset(big_word, 'w', CONTAINER_WORD_MAX);
    memset(big_image, 'i', CONTAINER_IMAGE_MAX - 72);
    memcpy(big_image + CONTAINER_IMAGE_MAX - 72, "@sha256:", 8);
    memset(big_image + CONTAINER_IMAGE_MAX - 64, 'f', 64);
}

static void t_the_run_list_is_built_whole(ctest_t *test) {
    container_spec spec = base_spec();
    CHECK(test, container_run_list(&spec, &list));
    CHECK_EQ_U64(test, list.count, 22u);
    CHECK(test, renders((container_fill){.run_id = 42u}, expected_full, sizeof expected_full - 1u));
}

static void t_the_run_id_fills_the_name(ctest_t *test) {
    container_spec spec = small_spec();
    CHECK(test, container_run_list(&spec, &list));
    CHECK_EQ_U64(test, list.count, 18u);
    CHECK(test, renders((container_fill){.run_id = 7u}, expected_small, sizeof expected_small - 1u));
    CHECK(test, renders((container_fill){.run_id = UINT64_MAX}, expected_largest_id, sizeof expected_largest_id - 1u));
}

static void t_the_login_and_harvest_lists_are_built_whole(ctest_t *test) {
    container_spec spec = small_spec();
    container_fill fill = {.run_id = 7u};
    spec.offline = true;
    CHECK(test, container_harvest_list(&spec, &list));
    CHECK(test, renders(fill, expected_harvest, sizeof expected_harvest - 1u));
    spec.mounts = login_mounts;
    spec.mount_count = 3u;
    CHECK(test, container_run_list(&spec, &list));
    CHECK(test, renders(fill, expected_login, sizeof expected_login - 1u));
}

static void t_the_pieces_mark_their_slots(ctest_t *test) {
    container_spec spec = base_spec();
    CHECK(test, container_run_list(&spec, &list));
    CHECK_EQ_STR(test, list.pieces[0].prefix, "/usr/bin/docker");
    CHECK_EQ_U64(test, list.pieces[0].slot, CONTAINER_FIXED);
    CHECK_EQ_STR(test, list.pieces[3].prefix, "--name=factory-");
    CHECK(test, list.pieces[3].suffix == NULL);
    CHECK_EQ_U64(test, list.pieces[3].slot, CONTAINER_RUN_ID);
    CHECK_EQ_STR(test, list.pieces[4].prefix, "--user=1000:1000");
    CHECK_EQ_STR(test, list.pieces[12].prefix, "--volume=/srv/factory/runs/");
    CHECK_EQ_STR(test, list.pieces[12].suffix, ":/work/repo");
    CHECK_EQ_U64(test, list.pieces[12].slot, CONTAINER_RUN_ID);
    CHECK_EQ_STR(test, list.pieces[13].prefix, "--volume=/srv/factory/cache/");
    CHECK_EQ_STR(test, list.pieces[13].suffix, ":/cache");
    CHECK_EQ_U64(test, list.pieces[13].slot, CONTAINER_RUN_ID);
    CHECK_EQ_STR(test, list.pieces[21].prefix, "task.json");
    CHECK_EQ_U64(test, list.pieces[21].slot, CONTAINER_FIXED);
}

static void t_the_kill_list_names_the_container(ctest_t *test) {
    container_spec spec = base_spec();
    CHECK(test, container_kill_list(&spec, &list));
    CHECK_EQ_U64(test, list.count, 4u);
    CHECK_EQ_STR(test, list.pieces[3].prefix, "factory-");
    CHECK_EQ_U64(test, list.pieces[3].slot, CONTAINER_VALUE);
    CHECK(test, renders((container_fill){.run_id = 9u, .value = 42u}, expected_kill, sizeof expected_kill - 1u));
}

static void t_a_bad_spec_or_a_small_buffer_builds_nothing(ctest_t *test) {
    container_spec spec = small_spec();
    container_fill fill = {.run_id = 7u};
    char digits[CONTAINER_DIGITS_MAX];
    CHECK(test, container_run_list(&spec, &list));
    CHECK_EQ_U64(test, container_render(&list, fill, text, sizeof expected_small - 2u), 0u);
    CHECK_EQ_U64(test, container_render(&list, fill, text, sizeof expected_small - 1u), sizeof expected_small - 1u);
    CHECK_EQ_U64(test, container_render(NULL, fill, text, sizeof text), 0u);
    CHECK(test, !container_run_list(&spec, NULL));
    spec.image = "busybox:latest";
    CHECK(test, !container_run_list(&spec, &list));
    CHECK_EQ_U64(test, list.count, 0u);
    CHECK(test, !container_kill_list(&spec, &list));
    CHECK_EQ_U64(test, container_decimal(0u, digits), 1u);
    CHECK_EQ_U64(test, digits[0], '0');
}

static void t_the_most_pieces_a_spec_can_give_fit(ctest_t *test) {
    const char *five[CONTAINER_WORDS_MAX] = {"a", "b", "c", "d", "e"};
    container_mount seven[CONTAINER_MOUNTS_MAX] = {{"/srv/r", "/work/repo", true, false}, {"/srv/c", "/cache", true, false},
                                                   {"/srv/t", "/work/repo/gate/toolchains/prefetched", false, true},
                                                   {"/srv/b", "/work/brief", true, true},
                                                   {"/srv/l", "/run/factory/agy-login", false, true},
                                                   {"/srv/o/1/box", "/run/factory/out", false, true},
                                                   {"/srv/o/1/box/hosts", "/etc/hosts", false, true}};
    container_spec spec = small_spec();
    spec.env_file = "/srv/e";
    spec.command = five;
    spec.command_count = CONTAINER_WORDS_MAX;
    spec.mounts = seven;
    spec.mount_count = CONTAINER_MOUNTS_MAX;
    spec.offline = true;
    CHECK(test, container_run_list(&spec, &list));
    CHECK_EQ_U64(test, list.count, 31u);
    CHECK(test, list.count <= CONTAINER_PIECES_MAX);
}

static void t_the_largest_spec_fits(ctest_t *test) {
    const char *five[CONTAINER_WORDS_MAX] = {big_word, big_word, big_word, big_word, big_word};
    container_mount pair[CONTAINER_MOUNTS_MAX] = {{big_source, "/work/repo", true, false}, {big_source, "/cache", true, false},
                                                  {big_source, "/work/repo/gate/toolchains/prefetched", false, true},
                                                  {big_source, "/run/factory/model.key", false, true},
                                                  {big_source, "/work/brief", true, true}};
    container_spec spec = {.docker = big_docker, .prefix = big_prefix, .image = big_image, .env_file = big_env,
                           .command = five, .mounts = pair, .memory_bytes = UINT64_MAX,
                           .command_count = CONTAINER_WORDS_MAX, .mount_count = WITH_KEY,
                           .cpu_millis = CONTAINER_CPU_MILLIS_MAX, .pids = CONTAINER_PIDS_MAX};
    fill_largest();
    CHECK(test, container_spec_ok(&spec));
    CHECK(test, container_run_list(&spec, &list));
    CHECK_EQ_U64(test, list.count, 28u);
    CHECK_EQ_U64(test, list.used, 3835u);
}

static void t_the_largest_spec_with_a_login_fits(ctest_t *test) {
    const char *three[] = {big_word, big_word, big_word};
    container_mount seven[CONTAINER_MOUNTS_MAX] = {{big_source, "/work/repo", true, false}, {big_source, "/cache", true, false},
                                                   {big_source, "/work/repo/gate/toolchains/prefetched", false, true},
                                                   {big_source, "/work/brief", true, true},
                                                   {big_source, "/run/factory/agy-login", false, true},
                                                   {big_way, "/run/factory/out", false, true},
                                                   {big_hosts, "/etc/hosts", false, true}};
    container_spec spec = {.docker = big_docker, .prefix = big_prefix, .image = big_image, .command = three, .mounts = seven,
                           .memory_bytes = UINT64_MAX, .command_count = 3u, .mount_count = CONTAINER_MOUNTS_MAX,
                           .cpu_millis = CONTAINER_CPU_MILLIS_MAX, .pids = CONTAINER_PIDS_MAX, .offline = true};
    fill_largest();
    CHECK(test, container_run_list(&spec, &list));
    CHECK_EQ_U64(test, list.count, 28u);
    CHECK_EQ_U64(test, list.used, 3685u);
}

CTEST_SUITE("container_build",
            {"the_run_list_is_built_whole", t_the_run_list_is_built_whole},
            {"the_run_id_fills_the_name", t_the_run_id_fills_the_name},
            {"the_login_and_harvest_lists_are_built_whole", t_the_login_and_harvest_lists_are_built_whole},
            {"the_pieces_mark_their_slots", t_the_pieces_mark_their_slots},
            {"the_kill_list_names_the_container", t_the_kill_list_names_the_container},
            {"a_bad_spec_or_a_small_buffer_builds_nothing", t_a_bad_spec_or_a_small_buffer_builds_nothing},
            {"the_most_pieces_a_spec_can_give_fit", t_the_most_pieces_a_spec_can_give_fit},
            {"the_largest_spec_fits", t_the_largest_spec_fits},
            {"the_largest_spec_with_a_login_fits", t_the_largest_spec_with_a_login_fits})
