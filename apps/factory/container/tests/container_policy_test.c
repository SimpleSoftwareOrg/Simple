#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/factory/container/container.h"
#include "apps/factory/container/container_policy.h"

enum { WORDS = 21, IMAGE_AT = 19, CLONE_AT = 11, CACHE_AT = 12, TOOLS_AT = 13, RUN = 42, BYTES = 4096, MORE = 5, LOGIN = 4 };
enum { MEMORY_AT = 14, SWAP_AT = 15, CORE_AT = 16 };

static const char *const good[WORDS] = {
    "/usr/bin/docker", "run", "--init", "--name=factory-42", "--user=1000:1000", "--cap-drop=ALL",
    "--security-opt=no-new-privileges", "--read-only", "--tmpfs=/tmp:rw,nosuid,nodev,size=1073741824", "--network=bridge",
    "--env=HOME=/tmp/home", "--volume=/srv/factory/runs/42:/work/repo", "--volume=/srv/factory/cache/42:/cache",
    "--volume=/srv/factory/toolchains/29b32a9501b3cfc9:/work/repo/gate/toolchains/prefetched:ro", "--memory=4294967296",
    "--memory-swap=4294967296", "--ulimit=core=0",
    "--cpus=1.500", "--pids-limit=256", "agent@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c",
    "agent-harness"};

static const char login_mount[] = "--volume=/srv/factory/secrets/login:/run/factory/agy-login:ro";
static const char out_mount[] = "--volume=/srv/factory/out/1/box:/run/factory/out:ro";
static const char hosts_mount[] = "--volume=/srv/factory/out/1/box/hosts:/etc/hosts:ro";
static const char stand_in_mount[] = "--volume=/srv/factory/out/1/box/model.key:/run/factory/model.key:ro";
static const char key_mount[] = "--volume=/srv/factory/secrets/model.key:/run/factory/model.key:ro";
static const char disk_flag[] = "--tmpfs=/run/factory/tmp:rw,exec,nosuid,nodev,size=2147483648,mode=1777";
static const char *words[WORDS + MORE];
static char bytes[BYTES];

static size_t pack(uint32_t count) {
    size_t used = 0;
    for (uint32_t index = 0; index < count; index++) {
        size_t len = strlen(words[index]) + 1u;
        memcpy(bytes + used, words[index], len);
        used += len;
    }
    return used;
}

static container_verdict check_words(uint32_t count) {
    return container_policy_check(bytes, pack(count), RUN, CONTAINER_FIRST_PLACE);
}

static container_verdict replaced(uint32_t slot, const char *text) {
    memcpy(words, good, sizeof good);
    words[slot] = text;
    return check_words(WORDS);
}

static container_verdict without(uint32_t slot) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < WORDS; index++) {
        if (index != slot) words[count++] = good[index];
    }
    return check_words(WORDS - 1u);
}

static container_verdict with_extra(const char *text) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < WORDS; index++) {
        if (index == IMAGE_AT) words[count++] = text;
        words[count++] = good[index];
    }
    return check_words(WORDS + 1u);
}

static container_verdict login_run(const char *network, const char *const *more, uint32_t count) {
    uint32_t used = 0;
    for (uint32_t index = 0; index < WORDS; index++) {
        for (uint32_t each = 0; index == IMAGE_AT && each < count; each++) words[used++] = more[each];
        words[used++] = strcmp(good[index], "--network=bridge") == 0 ? network : good[index];
    }
    return check_words(used);
}

static container_verdict harvest_on(const char *network, const char *extra) {
    (void)login_run(network, &extra, 1u);
    return container_policy_check_harvest(bytes, pack(WORDS + 1u), RUN);
}

static void t_the_valid_list_passes(ctest_t *test) {
    CHECK_EQ_U64(test, replaced(0, good[0]), CONTAINER_POLICY_OK);
    CHECK_EQ_U64(test, without(CLONE_AT), CONTAINER_POLICY_OK);
    CHECK_EQ_U64(test, without(CACHE_AT), CONTAINER_POLICY_OK);
    CHECK_EQ_U64(test, without(TOOLS_AT), CONTAINER_POLICY_OK);
    CHECK_EQ_U64(test, with_extra("--env-file=/srv/factory/agent.env"), CONTAINER_POLICY_OK);
    CHECK_EQ_U64(test, replaced(WORDS - 1u, "--privileged"), CONTAINER_POLICY_OK);
}

static void t_every_never_row_is_refused(ctest_t *test) {
    uint32_t never = 0;
    for (uint32_t index = 0; index < CONTAINER_RULES; index++) {
        if (container_rules[index].need != CONTAINER_NEVER) continue;
        never++;
        CHECK_EQ_U64(test, with_extra(container_rules[index].text), CONTAINER_POLICY_FORBIDDEN);
    }
    CHECK_EQ_U64(test, never, 23u);
}

static void t_the_dangerous_flags_are_refused(ctest_t *test) {
    static const char *const flags[] = {
        "--privileged", "--privileged=true", "--pid=host", "--network=host", "--net=host", "--device=/dev/kvm",
        "--cap-add=SYS_ADMIN", "--cap-drop=NET_RAW", "--security-opt=seccomp=unconfined", "--user=0:0",
        "--mount=type=bind,source=/,target=/host", "-v", "--volumes-from=other", "--userns=host", "--ipc=host",
        "--env=OPENCODE_API_KEY=x", "--tmpfs=/home", "--runtime=runc"};
    for (size_t index = 0; index < sizeof flags / sizeof flags[0]; index++) {
        CHECK_EQ_U64(test, with_extra(flags[index]), CONTAINER_POLICY_FORBIDDEN);
    }
    CHECK_EQ_U64(test, with_extra("--foo"), CONTAINER_POLICY_UNKNOWN);
    CHECK_EQ_U64(test, with_extra("--volume"), CONTAINER_POLICY_UNKNOWN);
    CHECK_EQ_U64(test, with_extra("--read-only=false"), CONTAINER_POLICY_UNKNOWN);
    CHECK_EQ_U64(test, with_extra("--rm=false"), CONTAINER_POLICY_UNKNOWN);
}

static void t_each_required_flag_is_needed_once(ctest_t *test) {
    static const uint32_t required[] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 14, 15, 16, 17, 18};
    for (size_t index = 0; index < sizeof required / sizeof required[0]; index++) {
        CHECK_EQ_U64(test, without(required[index]), CONTAINER_POLICY_MISSING);
        CHECK_EQ_U64(test, with_extra(good[required[index]]), CONTAINER_POLICY_TWICE);
    }
}

static void t_only_the_harvest_is_removed_by_docker(ctest_t *test) {
    CHECK_EQ_U64(test, with_extra("--rm"), CONTAINER_POLICY_FORBIDDEN);
    CHECK_EQ_U64(test, harvest_on(container_offline, "--rm"), CONTAINER_POLICY_OK);
    CHECK_EQ_U64(test, with_extra("--init"), CONTAINER_POLICY_TWICE);
    CHECK_EQ_U64(test, harvest_on(container_offline, "--env-file=/srv/factory/agent.env"), CONTAINER_POLICY_MISSING);
}

static void t_a_harvest_on_a_network_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, harvest_on("--network=bridge", "--rm"), CONTAINER_POLICY_FORBIDDEN);
    CHECK_EQ_U64(test, harvest_on("--network=host", "--rm"), CONTAINER_POLICY_FORBIDDEN);
    CHECK_EQ_U64(test, harvest_on("--read-only", "--rm"), CONTAINER_POLICY_TWICE);
}

static void t_clone_mounts_outside_the_table_are_refused(ctest_t *test) {
    static const char *const clones[] = {
        "--volume=/home/agent/42:/work/repo", "--volume=/root/42:/work/repo", "--volume=/run/42:/work/repo",
        "--volume=/var/run/42:/work/repo", "--volume=/var/lib/docker/42:/work/repo", "--volume=/etc/42:/work/repo",
        "--volume=/proc/42:/work/repo", "--volume=/home:/work/repo", "--volume=/data/../home/42:/work/repo",
        "--volume=/data//42:/work/repo", "--volume=/srv/factory/runs/41:/work/repo", "--volume=/srv/factory/runs/42:/work",
        "--volume=/srv/factory/runs/42:/", "--volume=/srv/factory/runs/42", "--volume=/srv/factory/runs/42:/work/repo:ro",
        "--volume=relative/42:/work/repo", "--volume=/data/docker.sock/42:/work/repo"};
    for (size_t index = 0; index < sizeof clones / sizeof clones[0]; index++) {
        CHECK_EQ_U64(test, replaced(CLONE_AT, clones[index]), CONTAINER_POLICY_MOUNT);
    }
    CHECK_EQ_U64(test, replaced(CACHE_AT, good[CLONE_AT]), CONTAINER_POLICY_TWICE);
    memcpy(words, good, sizeof good);
    CHECK_EQ_U64(test, container_policy_check(bytes, pack(WORDS), RUN - 1u, CONTAINER_FIRST_PLACE), CONTAINER_POLICY_MOUNT);
}

static void t_other_mounts_outside_the_table_are_refused(ctest_t *test) {
    static const char *const tools[] = {
        "--volume=/var/run/docker.sock:/work/repo/gate/toolchains/prefetched:ro",
        "--volume=/run/docker.sock:/work/repo/gate/toolchains/prefetched:ro",
        "--volume=/data/x/docker.sock:/work/repo/gate/toolchains/prefetched:ro",
        "--volume=/:/work/repo/gate/toolchains/prefetched:ro", "--volume=/home/agent:/work/repo/gate/toolchains/prefetched:ro",
        "--volume=/srv/factory/toolchains/k:/work/repo/gate/toolchains/prefetched"};
    for (size_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        CHECK_EQ_U64(test, replaced(TOOLS_AT, tools[index]), CONTAINER_POLICY_MOUNT);
    }
    CHECK_EQ_U64(test, replaced(CACHE_AT, "--volume=/srv/factory/cache/42:/cache:ro"), CONTAINER_POLICY_MOUNT);
    CHECK_EQ_U64(test, replaced(CACHE_AT, "--volume=/srv/factory/cache:/cache"), CONTAINER_POLICY_MOUNT);
    CHECK_EQ_U64(test, with_extra("--volume=/srv/factory/secrets/model.key:/run/factory/model.key"), CONTAINER_POLICY_MOUNT);
    CHECK_EQ_U64(test, with_extra("--volume=/home/agent/model.key:/run/factory/model.key:ro"), CONTAINER_POLICY_MOUNT);
    CHECK_EQ_U64(test, with_extra("--volume=/srv/factory/secrets/model.key:/run/factory/other.key:ro"), CONTAINER_POLICY_MOUNT);
}

static void t_a_login_is_mounted_read_only_and_only_offline(ctest_t *test) {
    static const char *const whole[MORE] = {login_mount, out_mount, hosts_mount, disk_flag, key_mount};
    static const char *const key_first[MORE] = {key_mount, login_mount, out_mount, hosts_mount, disk_flag};
    static const char *const writes[MORE] = {"--volume=/srv/factory/secrets/login:/run/factory/agy-login", out_mount, hosts_mount, disk_flag};
    static const char *const at_home[MORE] = {"--volume=/home/agent/login:/run/factory/agy-login:ro", out_mount, hosts_mount, disk_flag};
    size_t len;
    CHECK_EQ_U64(test, login_run(container_offline, whole, LOGIN), CONTAINER_POLICY_OK);
    len = pack(WORDS + LOGIN);
    CHECK_EQ_U64(test, container_policy_check_harvest(bytes, len, RUN), CONTAINER_POLICY_MOUNT);
    CHECK_EQ_U64(test, login_run("--network=bridge", whole, LOGIN), CONTAINER_POLICY_FORBIDDEN);
    CHECK_EQ_U64(test, login_run("--network=host", whole, LOGIN), CONTAINER_POLICY_FORBIDDEN);
    CHECK_EQ_U64(test, login_run(container_offline, whole, 0u), CONTAINER_POLICY_FORBIDDEN);
    CHECK_EQ_U64(test, login_run(container_offline, whole, 1u), CONTAINER_POLICY_MISSING);
    CHECK_EQ_U64(test, login_run(container_offline, whole, 2u), CONTAINER_POLICY_MISSING);
    CHECK_EQ_U64(test, login_run(container_offline, whole, MORE), CONTAINER_POLICY_MOUNT);
    CHECK_EQ_U64(test, login_run(container_offline, key_first, MORE), CONTAINER_POLICY_MOUNT);
    CHECK_EQ_U64(test, login_run(container_offline, writes, LOGIN), CONTAINER_POLICY_MOUNT);
    CHECK_EQ_U64(test, login_run(container_offline, at_home, LOGIN), CONTAINER_POLICY_MOUNT);
    CHECK_EQ_U64(test, with_extra(container_offline), CONTAINER_POLICY_FORBIDDEN);
}

static void t_a_model_key_is_the_stand_in_of_its_way_out(ctest_t *test) {
    static const char *const whole[MORE] = {stand_in_mount, out_mount, hosts_mount, disk_flag, login_mount};
    static const char *const real[LOGIN] = {key_mount, out_mount, hosts_mount, disk_flag};
    static const char *const longer[LOGIN] = {"--volume=/srv/factory/out/1/box/a/model.key:/run/factory/model.key:ro", out_mount, hosts_mount, disk_flag};
    static const char *const beside[LOGIN] = {"--volume=/srv/factory/out/2/box/model.key:/run/factory/model.key:ro", out_mount, hosts_mount, disk_flag};
    static const char *const other[LOGIN] = {"--volume=/srv/factory/out/1/box/ca.crt:/run/factory/model.key:ro", out_mount, hosts_mount, disk_flag};
    static const char *const neither[] = {out_mount, hosts_mount, disk_flag};
    CHECK_EQ_U64(test, login_run(container_offline, whole, LOGIN), CONTAINER_POLICY_OK);
    CHECK_EQ_U64(test, container_policy_check_harvest(bytes, pack(WORDS + LOGIN), RUN), CONTAINER_POLICY_MOUNT);
    CHECK_EQ_U64(test, login_run("--network=bridge", whole, LOGIN), CONTAINER_POLICY_FORBIDDEN);
    CHECK_EQ_U64(test, login_run(container_offline, whole, 1u), CONTAINER_POLICY_MISSING);
    CHECK_EQ_U64(test, login_run(container_offline, whole, 2u), CONTAINER_POLICY_MISSING);
    CHECK_EQ_U64(test, login_run(container_offline, whole, MORE), CONTAINER_POLICY_MOUNT);
    CHECK_EQ_U64(test, login_run(container_offline, neither, LOGIN - 1u), CONTAINER_POLICY_MISSING);
    CHECK_EQ_U64(test, login_run(container_offline, real, LOGIN), CONTAINER_POLICY_PLACE);
    CHECK_EQ_U64(test, login_run(container_offline, longer, LOGIN), CONTAINER_POLICY_PLACE);
    CHECK_EQ_U64(test, login_run(container_offline, beside, LOGIN), CONTAINER_POLICY_PLACE);
    CHECK_EQ_U64(test, login_run(container_offline, other, LOGIN), CONTAINER_POLICY_PLACE);
    CHECK(test, with_extra(key_mount) != CONTAINER_POLICY_OK && with_extra(stand_in_mount) != CONTAINER_POLICY_OK);
}

static void t_a_login_brings_its_own_disk(ctest_t *test) {
    static const char *const bare[] = {login_mount, out_mount, hosts_mount, disk_flag, disk_flag};
    static const char *const harvest[] = {"--rm", disk_flag};
    CHECK_EQ_U64(test, login_run(container_offline, bare, LOGIN - 1u), CONTAINER_POLICY_MISSING);
    CHECK_EQ_U64(test, login_run(container_offline, bare, LOGIN), CONTAINER_POLICY_OK);
    CHECK_EQ_U64(test, login_run(container_offline, bare, LOGIN + 1u), CONTAINER_POLICY_TWICE);
    CHECK_EQ_U64(test, with_extra(disk_flag), CONTAINER_POLICY_FORBIDDEN);
    (void)login_run(container_offline, harvest, 2u);
    CHECK_EQ_U64(test, container_policy_check_harvest(bytes, pack(WORDS + 2u), RUN), CONTAINER_POLICY_FORBIDDEN);
}

static void t_no_other_disk_is_let_in(ctest_t *test) {
    static const char *const others[] = {
        "--tmpfs=/run/factory/tmp:rw,exec,nosuid,nodev,size=1073741824,mode=1777",
        "--tmpfs=/run/factory/tmp:rw,exec,nodev,size=2147483648,mode=1777",
        "--tmpfs=/run/factory/tmp:rw,exec,nosuid,size=2147483648,mode=1777",
        "--tmpfs=/run/factory/tmp:rw,nosuid,nodev,size=2147483648,mode=1777",
        "--tmpfs=/run/factory:rw,exec,nosuid,nodev,size=2147483648,mode=1777",
        "--tmpfs=/tmp:rw,exec,nosuid,nodev,size=2147483648,mode=1777"};
    const char *more[] = {login_mount, out_mount, hosts_mount, NULL};
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        more[LOGIN - 1u] = others[index];
        CHECK_EQ_U64(test, login_run(container_offline, more, LOGIN), CONTAINER_POLICY_FORBIDDEN);
    }
}

static container_verdict limits(const char *memory, const char *swap) {
    memcpy(words, good, sizeof good);
    words[MEMORY_AT] = memory;
    words[SWAP_AT] = swap;
    return check_words(WORDS);
}

static void t_no_container_may_swap(ctest_t *test) {
    static const char *const others[] = {"--memory-swap=4294967297", "--memory-swap=429496729", "--memory-swap=8589934592",
                                         "--memory-swap=0", "--memory-swap=-1", "--memory-swap=", "--memory-swap=4g"};
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK_EQ_U64(test, replaced(SWAP_AT, others[index]), CONTAINER_POLICY_SWAP);
    }
    CHECK_EQ_U64(test, limits("--memory=0", "--memory-swap=0"), CONTAINER_POLICY_SWAP);
    CHECK_EQ_U64(test, limits("--memory=-1", "--memory-swap=-1"), CONTAINER_POLICY_SWAP);
    CHECK_EQ_U64(test, limits("--memory=4g", "--memory-swap=4g"), CONTAINER_POLICY_SWAP);
    CHECK_EQ_U64(test, limits("--memory=", "--memory-swap="), CONTAINER_POLICY_SWAP);
    CHECK_EQ_U64(test, limits("--memory-swap=4294967296", "--memory=4294967296"), CONTAINER_POLICY_OK);
    CHECK_EQ_U64(test, without(SWAP_AT), CONTAINER_POLICY_MISSING);
    CHECK_EQ_U64(test, with_extra("--memory-swap=4294967296"), CONTAINER_POLICY_TWICE);
    CHECK_EQ_U64(test, with_extra("--memory-swap"), CONTAINER_POLICY_UNKNOWN);
    CHECK_EQ_U64(test, with_extra("--memory-swappiness=0"), CONTAINER_POLICY_UNKNOWN);
}

static void t_no_container_may_write_a_core_file(ctest_t *test) {
    static const char *const others[] = {"--ulimit=core=0:0", "--ulimit=core=-1", "--ulimit=core=1", "--ulimit=core=00",
                                         "--ulimit=core=0 ", "--ulimit=core=", "--ulimit=nofile=1024", "--ulimit"};
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK_EQ_U64(test, replaced(CORE_AT, others[index]), CONTAINER_POLICY_FORBIDDEN);
        CHECK_EQ_U64(test, with_extra(others[index]), CONTAINER_POLICY_FORBIDDEN);
    }
    CHECK_EQ_U64(test, without(CORE_AT), CONTAINER_POLICY_MISSING);
    CHECK_EQ_U64(test, with_extra("--ulimit=core=0"), CONTAINER_POLICY_TWICE);
}

static void t_the_private_places_are_named(ctest_t *test) {
    CHECK(test, container_place_private("/run/factory/agy-login") && container_place_private("/run/factory/model.key"));
    CHECK(test, container_place_private("/run/factory/out") && container_place_private("/etc/hosts"));
    CHECK(test, !container_place_private("/work/brief") && !container_place_private(NULL));
}

static void t_a_secret_of_the_host_lies_in_a_plain_place(ctest_t *test) {
    static const char *const bad[] = {"/home/agent/model.key", "/root/model.key", "/run/model.key", "/etc/model.key", "/srv/../home/key", "key", "", "/"};
    CHECK(test, container_source_allowed("/srv/factory/secrets/model.key") && !container_source_allowed(NULL));
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, !container_source_allowed(bad[index]));
}

static void t_the_list_shape_is_checked(ctest_t *test) {
    size_t len;
    CHECK_EQ_U64(test, replaced(1, "create"), CONTAINER_POLICY_NOT_RUN);
    CHECK_EQ_U64(test, replaced(0, "docker"), CONTAINER_POLICY_NOT_RUN);
    CHECK_EQ_U64(test, replaced(IMAGE_AT, "busybox"), CONTAINER_POLICY_NO_IMAGE);
    CHECK_EQ_U64(test, replaced(5, ""), CONTAINER_POLICY_MALFORMED);
    memcpy(words, good, sizeof good);
    CHECK_EQ_U64(test, check_words(IMAGE_AT), CONTAINER_POLICY_NO_IMAGE);
    len = pack(WORDS);
    CHECK_EQ_U64(test, container_policy_check(bytes, len - 1u, RUN, CONTAINER_FIRST_PLACE), CONTAINER_POLICY_MALFORMED);
    CHECK_EQ_U64(test, container_policy_check(bytes, 0u, RUN, CONTAINER_FIRST_PLACE), CONTAINER_POLICY_MALFORMED);
    CHECK_EQ_U64(test, container_policy_check(NULL, len, RUN, CONTAINER_FIRST_PLACE), CONTAINER_POLICY_MALFORMED);
}

static void t_the_table_holds_the_policy(ctest_t *test) {
    uint32_t needs[CONTAINER_WITH_LOGIN + 1] = {0};
    uint32_t read_only = 0;
    for (uint32_t index = 0; index < CONTAINER_RULES; index++) needs[container_rules[index].need]++;
    CHECK_EQ_U64(test, needs[CONTAINER_REQUIRED], 13u);
    CHECK_EQ_U64(test, needs[CONTAINER_ONLINE], 1u);
    CHECK_EQ_U64(test, needs[CONTAINER_OFFLINE], 1u);
    CHECK_EQ_U64(test, needs[CONTAINER_WITH_LOGIN], 1u);
    CHECK_EQ_STR(test, container_guards[CONTAINER_NETWORK_GUARD], "--network=bridge");
    CHECK_EQ_U64(test, needs[CONTAINER_HARVEST], 1u);
    CHECK_EQ_U64(test, needs[CONTAINER_ALLOWED], 2u);
    CHECK_EQ_U64(test, needs[CONTAINER_NEVER], 23u);
    for (uint32_t index = 0; index < CONTAINER_GUARDS; index++) {
        CHECK_EQ_STR(test, container_rules[index + 2u].text, container_guards[index]);
    }
    for (uint32_t index = 0; index < CONTAINER_PLACES; index++) read_only += container_places[index].read_only ? 1u : 0u;
    CHECK_EQ_U64(test, read_only, 6u);
    CHECK_EQ_STR(test, container_places[0].target, "/work/repo");
    CHECK_EQ_STR(test, container_places[3].target, "/run/factory/model.key");
    CHECK_EQ_STR(test, container_places[4].target, "/work/brief");
    CHECK(test, container_places[4].read_only && container_places[4].per_run);
    CHECK_EQ_STR(test, container_places[5].target, "/run/factory/agy-login");
    CHECK_EQ_STR(test, container_denied[0], "/home");
    CHECK_EQ_STR(test, container_denied[1], "/root");
}

CTEST_SUITE("container_policy",
            {"the_valid_list_passes", t_the_valid_list_passes},
            {"every_never_row_is_refused", t_every_never_row_is_refused},
            {"the_dangerous_flags_are_refused", t_the_dangerous_flags_are_refused},
            {"each_required_flag_is_needed_once", t_each_required_flag_is_needed_once},
            {"only_the_harvest_is_removed_by_docker", t_only_the_harvest_is_removed_by_docker},
            {"a_harvest_on_a_network_is_refused", t_a_harvest_on_a_network_is_refused},
            {"clone_mounts_outside_the_table_are_refused", t_clone_mounts_outside_the_table_are_refused},
            {"other_mounts_outside_the_table_are_refused", t_other_mounts_outside_the_table_are_refused},
            {"a_login_is_mounted_read_only_and_only_offline", t_a_login_is_mounted_read_only_and_only_offline},
            {"a_model_key_is_the_stand_in_of_its_way_out", t_a_model_key_is_the_stand_in_of_its_way_out},
            {"a_login_brings_its_own_disk", t_a_login_brings_its_own_disk},
            {"no_other_disk_is_let_in", t_no_other_disk_is_let_in},
            {"no_container_may_swap", t_no_container_may_swap},
            {"no_container_may_write_a_core_file", t_no_container_may_write_a_core_file},
            {"the_private_places_are_named", t_the_private_places_are_named},
            {"a_secret_of_the_host_lies_in_a_plain_place", t_a_secret_of_the_host_lies_in_a_plain_place},
            {"the_list_shape_is_checked", t_the_list_shape_is_checked},
            {"the_table_holds_the_policy", t_the_table_holds_the_policy})
