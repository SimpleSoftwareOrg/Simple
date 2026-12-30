#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/boxask/tests/boxaskkit.h"

enum { LONG_PATHS = 48 };

static char text[BOXASKKIT_TEXT];
static char list[BOXASK_LIST];
static char long_paths[LONG_PATHS][BOXASK_LONGEST];
static boxask ask;
static boxask_policy policy;

static const char expected[] =
    "/usr/bin/docker\nrun\n--init\n--name=factory-42\n--label=boxask=1\n--user=1000:1001\n--cap-drop=ALL\n"
    "--security-opt=no-new-privileges\n--read-only\n--tmpfs=/tmp:rw,nosuid,nodev,size=1073741824\n--network=bridge\n"
    "--env=HOME=/tmp/home\n--volume=/srv/factory/runs/42:/work/repo\n--volume=/srv/factory/briefs/42:/work/brief:ro\n"
    "--volume=/run/example/way.sock:/run/way.sock:ro\n--memory=4294967296\n--memory-swap=4294967296\n--ulimit=core=0\n"
    "--cpus=1.500\n--pids-limit=256\n--device-read-iops=/dev/example:800\n--device-write-iops=/dev/example:800\n"
    "agent@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c\nfactory-agent\ntask.json\n";

static boxask_refusal listed(const char *old, const char *next) {
    size_t used;
    boxask_refusal refusal;
    if (!boxaskkit_with(text, boxaskkit_ask, old, next)) return BOXASK_NO_FORM;
    refusal = boxask_read(&ask, core_str_from_cstr(text));
    if (refusal != BOXASK_FINE) return refusal;
    refusal = boxask_list(list, &used, &ask, &policy);
    for (size_t index = 0; index < used; index++) {
        if (list[index] == '\0') list[index] = '\n';
    }
    return refusal;
}

static void begin(ctest_t *test) {
    CHECK_EQ_U64(test, boxask_policy_read(&policy, core_str_from_cstr(boxaskkit_policy)), BOXASK_FINE);
}

static bool holds(const char *part) {
    return strstr(list, part) != NULL;
}

static void t_an_allowed_request_gives_this_list(ctest_t *test) {
    begin(test);
    CHECK_EQ_U64(test, listed("end\n", "end\n"), BOXASK_FINE);
    CHECK_EQ_STR(test, list, expected);
}

static void t_a_value_that_looks_like_an_option_stays_a_value(ctest_t *test) {
    begin(test);
    CHECK_EQ_U64(test, listed("word task.json\n", "word --privileged\nword --volume=/:/host\nword -v\n"), BOXASK_FINE);
    CHECK(test, holds("ebe529c\nfactory-agent\n--privileged\n--volume=/:/host\n-v\n"));
    CHECK_EQ_U64(test, listed("name factory-42", "name --privileged"), BOXASK_BAD_NAME);
    CHECK_EQ_U64(test, listed("word factory-agent", "word --privileged"), BOXASK_BAD_WORD);
}

static void t_the_program_decides_network_and_scratch(ctest_t *test) {
    begin(test);
    CHECK_EQ_U64(test, listed("word factory-agent", "word factory-harvest"), BOXASK_FINE);
    CHECK(test, holds("\n--network=none\n") && !holds("--network=bridge"));
    CHECK(test, holds("way.sock:ro\n--tmpfs=/run/scratch:rw,exec,nosuid,nodev,size=1048576,mode=1777\n--memory="));
}

static void t_a_processor_has_three_places(ctest_t *test) {
    begin(test);
    CHECK_EQ_U64(test, listed("processor 1500", "processor 1"), BOXASK_FINE);
    CHECK(test, holds("\n--cpus=0.001\n"));
    CHECK_EQ_U64(test, listed("processor 1500", "processor 1020"), BOXASK_FINE);
    CHECK(test, holds("\n--cpus=1.020\n"));
}

static void t_every_disk_gets_both_limits(ctest_t *test) {
    begin(test);
    policy.disks[1] = core_str_from_cstr("/dev/second");
    policy.disk_count = 2;
    CHECK_EQ_U64(test, listed("operations 800", "operations 799"), BOXASK_FINE);
    CHECK(test, holds("=/dev/example:799\n--device-read-iops=/dev/second:799\n--device-write-iops=/dev/second:799\n"));
}

static void t_a_refused_request_gives_no_list(ctest_t *test) {
    size_t used = 1;
    begin(test);
    CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(boxaskkit_ask)), BOXASK_FINE);
    ask.numbers[BOXASK_MEMORY]++;
    memset(list, 'x', sizeof list);
    CHECK_EQ_U64(test, boxask_list(list, &used, &ask, &policy), BOXASK_OVER_LIMIT);
    CHECK_EQ_U64(test, used, 0);
    CHECK_EQ_STR(test, list, "");
}

static core_str_t long_path(uint32_t slot, const char *start) {
    memset(long_paths[slot], 'a', sizeof long_paths[slot]);
    memcpy(long_paths[slot], start, strlen(start));
    long_paths[slot][BOXASK_LONGEST - 1] = "abcdefghijklmnopqrstuvwxyz"[slot % 26u];
    return (core_str_t){long_paths[slot], BOXASK_LONGEST};
}

static void fill_long(void) {
    uint32_t slot = 0;
    ask.folder_count = BOXASK_FOLDERS;
    ask.socket_count = BOXASK_SOCKETS;
    ask.command_count = BOXASK_COMMAND;
    policy.disk_count = BOXASK_DISKS;
    policy.socket_count = 1;
    policy.sockets[0] = long_path(slot++, "/run/example/");
    for (uint32_t index = 0; index < BOXASK_FOLDERS; index++) {
        ask.folders[index] = (boxask_folder){core_str_from_cstr("/srv/factory/x"), long_path(slot++, "/work/"), false};
    }
    for (uint32_t index = 0; index < BOXASK_SOCKETS; index++) {
        ask.sockets[index] = (boxask_folder){policy.sockets[0], long_path(slot++, "/work/s"), false};
    }
    for (uint32_t index = 0; index < BOXASK_DISKS; index++) policy.disks[index] = long_path(slot++, "/dev/");
    for (uint32_t index = 1; index < BOXASK_COMMAND; index++) ask.command[index] = policy.sockets[0];
}

static void t_a_list_that_does_not_fit_gives_nothing(ctest_t *test) {
    size_t used = 1;
    begin(test);
    CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(boxaskkit_ask)), BOXASK_FINE);
    fill_long();
    CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_FINE);
    CHECK_EQ_U64(test, boxask_list(list, &used, &ask, &policy), BOXASK_FINE);
    for (uint32_t index = 0; index < BOXASK_FOLDERS; index++) ask.folders[index].from = long_path(BOXASK_COMMAND, "/srv/factory/x/");
    CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_FINE);
    CHECK_EQ_U64(test, boxask_list(list, &used, &ask, &policy), BOXASK_TOO_LONG);
    CHECK_EQ_U64(test, used, 0);
    CHECK_EQ_STR(test, list, "");
}

static void t_a_request_that_does_not_fit_is_not_written(ctest_t *test) {
    begin(test);
    CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(boxaskkit_ask)), BOXASK_FINE);
    fill_long();
    CHECK(test, boxask_write(list, &ask) > 0u);
    for (uint32_t index = 0; index < BOXASK_FOLDERS; index++) ask.folders[index].from = policy.sockets[0];
    CHECK_EQ_U64(test, boxask_write(list, &ask), 0);
    CHECK_EQ_STR(test, list, "");
}

CTEST_SUITE("boxask_list",
            {"an_allowed_request_gives_this_list", t_an_allowed_request_gives_this_list},
            {"a_value_that_looks_like_an_option_stays_a_value", t_a_value_that_looks_like_an_option_stays_a_value},
            {"the_program_decides_network_and_scratch", t_the_program_decides_network_and_scratch},
            {"a_processor_has_three_places", t_a_processor_has_three_places},
            {"every_disk_gets_both_limits", t_every_disk_gets_both_limits},
            {"a_refused_request_gives_no_list", t_a_refused_request_gives_no_list},
            {"a_list_that_does_not_fit_gives_nothing", t_a_list_that_does_not_fit_gives_nothing},
            {"a_request_that_does_not_fit_is_not_written", t_a_request_that_does_not_fit_is_not_written})
