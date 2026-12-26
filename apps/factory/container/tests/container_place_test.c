#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/container/container.h"
#include "apps/factory/container/container_policy.h"
#include "ctest/ctest.h"

enum { RUN = 42, PLACE_MOUNTS = 3 };

static const char image[] = "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c";
static const char *const word[] = {"agent-harness"};
static container_list list;
static char text[CONTAINER_PROBE_BYTES];
static container_mount mounts[PLACE_MOUNTS];

static bool built(const char *out, const char *hosts, uint8_t place) {
    container_spec spec = {.docker = "/usr/bin/docker", .prefix = "factory", .image = image, .command = word,
                           .mounts = mounts, .memory_bytes = CONTAINER_MEMORY_MIN, .command_count = 1,
                           .mount_count = PLACE_MOUNTS, .cpu_millis = 1, .pids = 1, .offline = true, .place = place};
    mounts[0] = (container_mount){.source = "/srv/login", .target = "/run/factory/agy-login", .read_only = true};
    mounts[1] = (container_mount){.source = out, .target = "/run/factory/out", .read_only = true};
    mounts[2] = (container_mount){.source = hosts, .target = "/etc/hosts", .read_only = true};
    return container_run_list(&spec, &list);
}

static container_verdict asked_as(uint8_t place) {
    size_t len = container_render(&list, (container_fill){.run_id = RUN}, text, sizeof text);
    return container_policy_check(text, len, RUN, place);
}

static void t_each_place_takes_its_own_folder(ctest_t *test) {
    CHECK(test, built("/srv/out/1/box", "/srv/out/1/box/hosts", CONTAINER_FIRST_PLACE));
    CHECK_EQ_U64(test, asked_as(CONTAINER_FIRST_PLACE), CONTAINER_POLICY_OK);
    CHECK(test, built("/srv/out/2/box", "/srv/out/2/box/hosts", CONTAINER_SECOND_PLACE));
    CHECK_EQ_U64(test, asked_as(CONTAINER_SECOND_PLACE), CONTAINER_POLICY_OK);
}

static void t_the_second_place_is_refused_over_the_first_row(ctest_t *test) {
    CHECK(test, built("/srv/out/1/box", "/srv/out/1/box/hosts", CONTAINER_FIRST_PLACE));
    CHECK_EQ_U64(test, asked_as(CONTAINER_SECOND_PLACE), CONTAINER_POLICY_PLACE);
}

static void t_the_first_place_is_refused_over_the_second_row(ctest_t *test) {
    CHECK(test, built("/srv/out/2/box", "/srv/out/2/box/hosts", CONTAINER_SECOND_PLACE));
    CHECK_EQ_U64(test, asked_as(CONTAINER_FIRST_PLACE), CONTAINER_POLICY_PLACE);
    CHECK(test, !built("/srv/out/2/box", "/srv/out/2/box/hosts", CONTAINER_FIRST_PLACE));
    CHECK(test, !built("/srv/out/1/box", "/srv/out/2/box/hosts", CONTAINER_FIRST_PLACE));
    CHECK(test, !built("/srv/out/box", "/srv/out/box/hosts", CONTAINER_FIRST_PLACE));
}

static void t_the_hosts_file_is_beside_the_way_out(ctest_t *test) {
    CHECK(test, !built("/srv/out/2/box", "/srv/out/box/hosts", CONTAINER_SECOND_PLACE));
    CHECK(test, !built("/srv/out/2/box", "/srv/two/2/box/hosts", CONTAINER_SECOND_PLACE));
    CHECK(test, !built("/srv/out/2/box", "/srv/out/2/box/other", CONTAINER_SECOND_PLACE));
}

static void t_there_are_only_two_places(ctest_t *test) {
    CHECK(test, built("/srv/out/1/box", "/srv/out/1/box/hosts", CONTAINER_FIRST_PLACE));
    CHECK_EQ_U64(test, asked_as(0u), CONTAINER_POLICY_PLACE);
    CHECK_EQ_U64(test, asked_as(3u), CONTAINER_POLICY_PLACE);
    CHECK(test, !built("/srv/out/1/box", "/srv/out/1/box/hosts", 3u));
}

CTEST_SUITE("container_place",
            {"each_place_takes_its_own_folder", t_each_place_takes_its_own_folder},
            {"the_second_place_is_refused_over_the_first_row", t_the_second_place_is_refused_over_the_first_row},
            {"the_first_place_is_refused_over_the_second_row", t_the_first_place_is_refused_over_the_second_row},
            {"the_hosts_file_is_beside_the_way_out", t_the_hosts_file_is_beside_the_way_out},
            {"there_are_only_two_places", t_there_are_only_two_places})
