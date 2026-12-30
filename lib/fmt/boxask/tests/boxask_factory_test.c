#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/container/container.h"
#include "apps/factory/container/container_policy.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/boxask/tests/boxaskkit.h"

enum { RUN = 42, SHARED = 4, KEYED = 5, WITH_WAY = 7 };

#define IMAGE "agent@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c"
#define PLACEHOLDER "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c"
#define POLICY(rows)                                                                                                       \
    "boxpolicy 1\nclient /usr/bin/docker\nuser 1000\ngroup 1000\nprocessor 6000\nmemory 8589934592\noperations 2000\n"     \
    "processes 2048\nseconds 7200\ndisk /dev/example\nwrite /srv/factory/runs\nwrite /srv/factory/cache\n"                 \
    "read /srv/factory/briefs\nread /srv/factory/toolchains\n" rows "start none factory-harvest " IMAGE "\nend\n"
#define SHARED_MOUNTS                                                                                                      \
    {.source = "/srv/factory/runs", .target = "/work/repo", .per_run = true},                                              \
        {.source = "/srv/factory/cache", .target = "/cache", .per_run = true},                                             \
        {.source = "/srv/factory/briefs", .target = "/work/brief", .per_run = true, .read_only = true}, {                  \
        .source = "/srv/factory/toolchains/29b32a9501b3cfc9", .target = "/work/repo/gate/toolchains/prefetched", .read_only = true \
    }

static const char key_policy[] =
    POLICY("read /srv/factory/secrets\nstart bridge factory-agent " IMAGE "\nstart bridge awk " PLACEHOLDER "\n");
static const char way_policy[] =
    POLICY("offline /srv/factory/out\nstart none factory-agent " IMAGE
           "\nscratch 2147483648 /run/factory/tmp\nstart bridge awk " PLACEHOLDER "\n");
static const char login_policy[] =
    POLICY("offline /srv/factory/secrets\noffline /srv/factory/out\nstart none factory-agent " IMAGE
           "\nscratch 2147483648 /run/factory/tmp\n");

static const container_mount key_mounts[KEYED] = {
    SHARED_MOUNTS, {.source = "/srv/factory/secrets/model.key", .target = "/run/factory/model.key", .read_only = true}};
static const container_mount first_way_mounts[WITH_WAY] = {
    SHARED_MOUNTS,
    {.source = "/srv/factory/out/1/box/model.key", .target = "/run/factory/model.key", .read_only = true},
    {.source = "/srv/factory/out/1/box", .target = "/run/factory/out", .read_only = true},
    {.source = "/srv/factory/out/1/box/hosts", .target = "/etc/hosts", .read_only = true}};
static const container_mount second_way_mounts[WITH_WAY] = {
    SHARED_MOUNTS,
    {.source = "/srv/factory/out/2/box/model.key", .target = "/run/factory/model.key", .read_only = true},
    {.source = "/srv/factory/out/2/box", .target = "/run/factory/out", .read_only = true},
    {.source = "/srv/factory/out/2/box/hosts", .target = "/etc/hosts", .read_only = true}};
static const container_mount first_mounts[WITH_WAY] = {
    SHARED_MOUNTS,
    {.source = "/srv/factory/secrets/login", .target = "/run/factory/agy-login", .read_only = true},
    {.source = "/srv/factory/out/1/box", .target = "/run/factory/out", .read_only = true},
    {.source = "/srv/factory/out/1/box/hosts", .target = "/etc/hosts", .read_only = true}};
static const container_mount second_mounts[WITH_WAY] = {
    SHARED_MOUNTS,
    {.source = "/srv/factory/secrets/login", .target = "/run/factory/agy-login", .read_only = true},
    {.source = "/srv/factory/out/2/box", .target = "/run/factory/out", .read_only = true},
    {.source = "/srv/factory/out/2/box/hosts", .target = "/etc/hosts", .read_only = true}};

static const char *const key_words[] = {"factory-agent", "opencode-go/deepseek-v4.1-flash"};
static const char *const login_words[] = {"factory-agent", "agy", "gemini-helium-high"};
static const char *const harvest_words[] = {"factory-harvest"};
static const char *const placeholder_words[] = {
    "awk", "BEGIN{while(n<600){print(\"line\",++n)>\"/dev/stderr\";fflush();system(\"sleep\\0401\")}}"};

static char text[BOXASKKIT_TEXT];
static char list[BOXASK_LIST];
static char ours[BOXASK_LIST];
static char theirs[BOXASK_LIST];
static container_list built;
static boxask ask;
static boxask_policy policy;

static container_spec today(const container_mount *mounts, uint32_t count) {
    return (container_spec){.docker = "/usr/bin/docker", .prefix = "factory", .image = IMAGE, .mounts = mounts, .mount_count = count,
                            .memory_bytes = 8589934592, .cpu_millis = 6000, .pids = 2048};
}

static void put(core_buf_t *into, const char *first, const char *second) {
    core_buf_put_str(into, core_str_from_cstr(first));
    core_buf_put_str(into, core_str_from_cstr(second));
}

static void put_number(core_buf_t *into, const char *mark, uint64_t value) {
    put(into, mark, "");
    core_buf_put_u64(into, value);
}

static void put_mount(core_buf_t *into, const container_mount *mount) {
    put(into, mount->read_only ? "\nread " : "\nwrite ", mount->source);
    if (mount->per_run) put_number(into, "/", RUN);
    put(into, " ", mount->target);
}

static bool asks(const container_spec *spec) {
    core_buf_t into;
    if (!core_buf_init(&into, text, sizeof text)) return false;
    put(&into, "boxask 1\nname ", spec->prefix);
    put_number(&into, "-", RUN);
    put(&into, "\nimage ", spec->image);
    put_number(&into, "\nuser 1000\ngroup 1000\nprocessor ", spec->cpu_millis);
    put_number(&into, "\nmemory ", spec->memory_bytes);
    put_number(&into, "\noperations 2000\nprocesses ", spec->pids);
    put(&into, "\nseconds 7200", "");
    for (uint32_t index = 0; index < spec->mount_count; index++) put_mount(&into, &spec->mounts[index]);
    for (uint32_t index = 0; index < spec->command_count; index++) put(&into, "\nword ", spec->command[index]);
    put(&into, "\nend\n", "");
    return !core_buf_overflow(&into) && boxask_read(&ask, core_str_from_cstr(text)) == BOXASK_FINE;
}

static bool is_ours_alone(const char *word) {
    return strncmp(word, "--device-", strlen("--device-")) == 0 || strcmp(word, "--label=boxask=1") == 0;
}

static size_t shared_words(char *into, const char *from, size_t used) {
    size_t kept = 0;
    for (size_t place = 0; place < used; place += strlen(from + place) + 1u) {
        size_t len = strlen(from + place) + 1u;
        if (is_ours_alone(from + place) || strcmp(from + place, "--rm") == 0) continue;
        memcpy(into + kept, from + place, len);
        kept += len;
    }
    return kept;
}

static void compare(ctest_t *test, const container_spec *spec, bool harvest) {
    size_t used = 0;
    size_t mine;
    size_t other;
    CHECK(test, asks(spec));
    CHECK_EQ_U64(test, boxask_list(list, &used, &ask, &policy), BOXASK_FINE);
    mine = shared_words(ours, list, used);
    CHECK(test, harvest ? container_harvest_list(spec, &built) : container_run_list(spec, &built));
    used = container_render(&built, (container_fill){.run_id = RUN}, list, sizeof list);
    other = shared_words(theirs, list, used);
    CHECK_EQ_MEM(test, ours, mine, theirs, other);
    if (!harvest) CHECK_EQ_U64(test, container_policy_check(ours, mine, RUN, spec->place), CONTAINER_POLICY_OK);
}

static void compare_harvest(ctest_t *test) {
    container_spec spec = today(key_mounts, SHARED);
    spec.prefix = "factory-harvest";
    spec.command = harvest_words;
    spec.command_count = 1;
    spec.memory_bytes = 2147483648;
    spec.offline = true;
    compare(test, &spec, true);
}

static void t_what_the_factory_starts_today_is_allowed(ctest_t *test) {
    container_spec spec = today(first_way_mounts, WITH_WAY);
    spec.place = CONTAINER_FIRST_PLACE;
    spec.command = key_words;
    spec.command_count = 2;
    spec.offline = true;
    CHECK_EQ_U64(test, boxask_policy_read(&policy, core_str_from_cstr(way_policy)), BOXASK_FINE);
    compare(test, &spec, false);
    compare_harvest(test);
    spec.mounts = second_way_mounts;
    spec.place = CONTAINER_SECOND_PLACE;
    compare(test, &spec, false);
    spec.offline = false;
    spec.image = PLACEHOLDER;
    spec.command = placeholder_words;
    spec.mount_count = SHARED - 1;
    compare(test, &spec, false);
}

static void t_what_the_factory_starts_with_a_login_is_allowed(ctest_t *test) {
    container_spec spec = today(first_mounts, WITH_WAY);
    spec.place = CONTAINER_FIRST_PLACE;
    spec.command = login_words;
    spec.command_count = 3;
    spec.offline = true;
    CHECK_EQ_U64(test, boxask_policy_read(&policy, core_str_from_cstr(login_policy)), BOXASK_FINE);
    compare(test, &spec, false);
    compare_harvest(test);
    spec.mounts = second_mounts;
    spec.place = CONTAINER_SECOND_PLACE;
    compare(test, &spec, false);
}

static void t_a_key_on_an_open_network_is_refused_there(ctest_t *test) {
    container_spec spec = today(key_mounts, KEYED);
    size_t used = 0;
    spec.place = CONTAINER_FIRST_PLACE;
    spec.command = key_words;
    spec.command_count = 2;
    CHECK_EQ_U64(test, boxask_policy_read(&policy, core_str_from_cstr(key_policy)), BOXASK_FINE);
    CHECK(test, asks(&spec));
    CHECK_EQ_U64(test, boxask_list(list, &used, &ask, &policy), BOXASK_FINE);
    used = shared_words(ours, list, used);
    CHECK_EQ_U64(test, container_policy_check(ours, used, RUN, spec.place), CONTAINER_POLICY_FORBIDDEN);
    CHECK(test, !container_run_list(&spec, &built));
}

static void t_what_is_closed_there_is_closed_here(ctest_t *test) {
    container_spec spec = today(key_mounts, KEYED);
    spec.command = key_words;
    spec.command_count = 2;
    CHECK_EQ_U64(test, boxask_policy_read(&policy, core_str_from_cstr(key_policy)), BOXASK_FINE);
    CHECK(test, asks(&spec));
    for (uint32_t index = 0; index < CONTAINER_DENIED; index++) {
        core_buf_t into;
        CHECK(test, core_buf_init(&into, list, sizeof list));
        put(&into, container_denied[index], "/x");
        policy.roots[0].path = core_str_from_cstr(container_denied[index]);
        ask.folders[0].from = core_str_from_cstr(list);
        CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_OTHER_FOLDER);
    }
    policy.roots[0].path = core_str_from_cstr("/var");
    ask.folders[0].from = core_str_from_cstr("/var/lib");
    CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_OTHER_FOLDER);
    policy.roots[0].path = core_str_from_cstr("/open");
    ask.folders[0].from = core_str_from_cstr("/open/x");
    CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_FINE);
}

static void t_both_know_the_same_paths_and_images(ctest_t *test) {
    static const char *const paths[] = {"/a/b", "/A_z.9-", "/a/..b", "/a/...", "/a b", "/a/../b", "/a/.", "/a//b", "/a/", "a/b", "/", "/a:b", "/a\n"};
    static const char *const images[] = {IMAGE, "a/b-c.d_e@sha256:", "Agent@sha256:", "agent:1@sha256:", "@sha256:", "-a@sha256:", "a@b@sha256:"};
    container_mount mount = {.source = "/a", .target = "/b"};
    container_spec spec = today(&mount, 1);
    spec.command = harvest_words;
    spec.command_count = 1;
    CHECK(test, asks(&spec));
    for (size_t index = 0; index < sizeof paths / sizeof paths[0]; index++) {
        mount.source = paths[index];
        ask.folders[0].from = core_str_from_cstr(paths[index]);
        CHECK_EQ_U64(test, boxask_judge(&ask, &policy) != BOXASK_BAD_PATH, container_spec_ok(&spec));
    }
    mount.source = "/a";
    ask.folders[0].from = core_str_from_cstr("/a");
    for (size_t index = 0; index < sizeof images / sizeof images[0]; index++) {
        core_buf_t into;
        CHECK(test, core_buf_init(&into, list, sizeof list));
        put(&into, images[index], index == 0u ? "" : strchr(IMAGE, ':') + 1);
        spec.image = list;
        ask.image = core_str_from_cstr(list);
        CHECK_EQ_U64(test, boxask_judge(&ask, &policy) != BOXASK_BAD_IMAGE, container_spec_ok(&spec));
    }
}

CTEST_SUITE("boxask_factory",
            {"what_the_factory_starts_today_is_allowed", t_what_the_factory_starts_today_is_allowed},
            {"what_the_factory_starts_with_a_login_is_allowed", t_what_the_factory_starts_with_a_login_is_allowed},
            {"a_key_on_an_open_network_is_refused_there", t_a_key_on_an_open_network_is_refused_there},
            {"what_is_closed_there_is_closed_here", t_what_is_closed_there_is_closed_here},
            {"both_know_the_same_paths_and_images", t_both_know_the_same_paths_and_images})
