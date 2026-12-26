#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/boxask/tests/boxaskkit.h"

typedef struct refusal_row {
    const char *old;
    const char *next;
    boxask_refusal refusal;
} refusal_row;

typedef struct deep_row {
    const char *root;
    const char *folder;
    boxask_refusal refusal;
} deep_row;

#define ROWS(rows) (sizeof(rows) / sizeof((rows)[0]))

static char text[BOXASKKIT_TEXT];
static char deep_policy[BOXASKKIT_TEXT];
static char long_text[257];
static boxask ask;
static boxask_policy policy;
static const boxask no_ask;
static const boxask_policy no_policy;

static const refusal_row form_rows[] = {
    {"boxask 1", "boxask 2", BOXASK_NO_FORM},
    {"boxask 1\n", "", BOXASK_NO_FORM},
    {"boxask 1\n", "boxask 12\n", BOXASK_NO_FORM},
    {"name factory-42\n", "", BOXASK_NO_FORM},
    {"name factory-42\n", "name factory-42\nname factory-43\n", BOXASK_NO_FORM},
    {"user 1000\ngroup 1001\n", "group 1001\nuser 1000\n", BOXASK_NO_FORM},
    {"user 1000", "user 01000", BOXASK_NO_FORM},
    {"user 1000", "user +1000", BOXASK_NO_FORM},
    {"user 1000", "user 18446744073709551616", BOXASK_NO_FORM},
    {"seconds 3600\n", "seconds 3600\nprivileged 1\n", BOXASK_NO_FORM},
    {"seconds 3600\n", "seconds 3600\ndevice /dev/example\n", BOXASK_NO_FORM},
    {"seconds 3600\n", "seconds 3600\nnetwork host\n", BOXASK_NO_FORM},
    {"end\n", "end", BOXASK_NO_FORM},
    {"end\n", "end\n\n", BOXASK_NO_FORM},
    {"end\n", "end of it\n", BOXASK_NO_FORM},
    {"name factory-42", "name ", BOXASK_BAD_NAME},
    {"name factory-42", "name x", BOXASK_BAD_NAME},
    {"name factory-42", "name --privileged", BOXASK_BAD_NAME},
    {"name factory-42", "name Factory", BOXASK_BAD_NAME},
    {"name factory-42", "name aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", BOXASK_BAD_NAME},
    {"image agent@", "image -agent@", BOXASK_BAD_IMAGE},
    {"image agent@sha256:d", "image agent:latest@sha256:d", BOXASK_BAD_IMAGE},
    {"image agent@sha256:d", "image agent@sha256:", BOXASK_BAD_IMAGE},
    {"image agent@sha256:d", "image agent@sha256:D", BOXASK_BAD_IMAGE},
    {"user 1000", "user 0", BOXASK_BAD_NUMBER},
    {"group 1001", "group 0", BOXASK_BAD_NUMBER},
    {"user 1000", "user 2147483648", BOXASK_BAD_NUMBER},
    {"group 1001", "group 2147483648", BOXASK_BAD_NUMBER},
    {"processor 1500", "processor 0", BOXASK_BAD_NUMBER},
    {"processor 1500", "processor 1024001", BOXASK_BAD_NUMBER},
    {"memory 4294967296", "memory 6291455", BOXASK_BAD_NUMBER},
    {"memory 4294967296", "memory 9223372036854775808", BOXASK_BAD_NUMBER},
    {"operations 800", "operations 0", BOXASK_BAD_NUMBER},
    {"operations 800", "operations 1000000001", BOXASK_BAD_NUMBER},
    {"processes 256", "processes 0", BOXASK_BAD_NUMBER},
    {"processes 256", "processes 4194305", BOXASK_BAD_NUMBER},
    {"seconds 3600", "seconds 0", BOXASK_BAD_NUMBER},
    {"seconds 3600", "seconds 604801", BOXASK_BAD_NUMBER},
    {"/srv/factory/runs/42 ", "srv/factory/runs/42 ", BOXASK_BAD_PATH},
    {"/srv/factory/runs/42 ", "/srv/factory/runs/../secrets/42 ", BOXASK_BAD_PATH},
    {"/srv/factory/runs/42 ", "/srv/factory/runs/./42 ", BOXASK_BAD_PATH},
    {"/srv/factory/runs/42 ", "/srv/factory/runs//42 ", BOXASK_BAD_PATH},
    {"/srv/factory/runs/42 ", "/srv/factory/runs/42/ ", BOXASK_BAD_PATH},
    {"/srv/factory/runs/42 ", "/srv/factory/runs/42:/host ", BOXASK_BAD_PATH},
    {"/srv/factory/runs/42 ", "/ ", BOXASK_BAD_PATH},
    {" /work/repo\n", "\n", BOXASK_BAD_PATH},
    {" /work/repo\n", " /work/repo:ro\n", BOXASK_BAD_PATH},
    {" /work/repo\n", " /work/repo /cache\n", BOXASK_BAD_PATH},
    {"/run/example/way.sock ", "/run/../way.sock ", BOXASK_BAD_PATH},
    {"word factory-agent\nword task.json\n", "", BOXASK_BAD_WORD},
    {"word factory-agent", "word --privileged", BOXASK_BAD_WORD},
    {"word task.json", "word ", BOXASK_BAD_WORD},
    {"word task.json", "word two words", BOXASK_BAD_WORD},
    {"word task.json", "word \xc3\xa9", BOXASK_BAD_WORD},
    {" /work/repo\n", " /proc/self\n", BOXASK_RESERVED_PLACE},
    {" /work/repo\n", " /sys\n", BOXASK_RESERVED_PLACE},
    {" /work/repo\n", " /dev/shm\n", BOXASK_RESERVED_PLACE},
    {" /run/way.sock\n", " /tmp\n", BOXASK_RESERVED_PLACE},
    {" /work/brief\n", " /work/repo\n", BOXASK_TWICE},
    {" /run/way.sock\n", " /work/repo\n", BOXASK_TWICE},
};

static const refusal_row edge_rows[] = {
    {"user 1000", "user 1", BOXASK_FINE},
    {"user 1000", "user 2147483647", BOXASK_FINE},
    {"group 1001", "group 1", BOXASK_FINE},
    {"group 1001", "group 2147483647", BOXASK_FINE},
    {"processor 1500", "processor 1", BOXASK_FINE},
    {"processor 1500", "processor 1024000", BOXASK_FINE},
    {"memory 4294967296", "memory 6291456", BOXASK_FINE},
    {"memory 4294967296", "memory 9223372036854775807", BOXASK_FINE},
    {"operations 800", "operations 1", BOXASK_FINE},
    {"operations 800", "operations 1000000000", BOXASK_FINE},
    {"processes 256", "processes 1", BOXASK_FINE},
    {"processes 256", "processes 4194304", BOXASK_FINE},
    {"seconds 3600", "seconds 1", BOXASK_FINE},
    {"seconds 3600", "seconds 604800", BOXASK_FINE},
    {"name factory-42", "name x1", BOXASK_FINE},
    {"name factory-42", "name aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", BOXASK_FINE},
    {" /work/repo\n", " /device/tmp\n", BOXASK_FINE},
};

static const refusal_row judge_rows[] = {
    {"image agent@", "image other@", BOXASK_OTHER_IMAGE},
    {"image agent@sha256:d0", "image agent@sha256:d1", BOXASK_OTHER_IMAGE},
    {"word factory-agent", "word sh", BOXASK_OTHER_IMAGE},
    {"user 1000", "user 1001", BOXASK_OTHER_USER},
    {"user 1000", "user 999", BOXASK_OTHER_USER},
    {"group 1001", "group 1000", BOXASK_OTHER_USER},
    {"processor 1500", "processor 1501", BOXASK_OVER_LIMIT},
    {"memory 4294967296", "memory 4294967297", BOXASK_OVER_LIMIT},
    {"operations 800", "operations 801", BOXASK_OVER_LIMIT},
    {"processes 256", "processes 257", BOXASK_OVER_LIMIT},
    {"seconds 3600", "seconds 3601", BOXASK_OVER_LIMIT},
    {"/srv/factory/runs/42 ", "/srv/other/runs/42 ", BOXASK_OTHER_FOLDER},
    {"/srv/factory/runs/42 ", "/srv/factory ", BOXASK_OTHER_FOLDER},
    {"/srv/factory/runs/42 ", "/srv/factory2/runs/42 ", BOXASK_OTHER_FOLDER},
    {"/srv/factory/runs/42 ", "/srv/factory/runs/docker.sock ", BOXASK_OTHER_FOLDER},
    {"/srv/factory/runs/42 ", "/srv/factory/runs/x.sock/42 ", BOXASK_OTHER_FOLDER},
    {"write /srv/factory/runs/42 ", "write /srv/factory/runs ", BOXASK_OTHER_FOLDER},
    {"read /srv/factory/briefs/42 ", "read /srv/factory/runs ", BOXASK_OTHER_FOLDER},
    {"read /srv/factory/briefs/42 ", "read /srv/factory/secrets ", BOXASK_OTHER_FOLDER},
    {"read /srv/factory/briefs/42 ", "write /srv/factory/briefs/42 ", BOXASK_ONLY_READ},
    {"write /srv/factory/runs/42 ", "write /srv/factory/secrets/login ", BOXASK_ONLY_READ},
    {"read /srv/factory/briefs/42 ", "read /srv/factory/secrets/login ", BOXASK_ONLY_OFFLINE},
    {"/run/example/way.sock ", "/run/example/docker.sock ", BOXASK_OTHER_SOCKET},
    {"/run/example/way.sock ", "/run/example ", BOXASK_OTHER_SOCKET},
};

static const refusal_row policy_rows[] = {
    {"boxpolicy 1", "boxpolicy 2", BOXASK_NO_FORM},
    {"boxpolicy 1\n", "boxpolicy 1 x\n", BOXASK_NO_FORM},
    {"disk /dev/example\n", "", BOXASK_NO_FORM},
    {"seconds 3600\n", "", BOXASK_NO_FORM},
    {"scratch 1048576 ", "scratch 01 ", BOXASK_NO_FORM},
    {"end\n", "end\nend\n", BOXASK_NO_FORM},
    {"client /usr", "client usr", BOXASK_BAD_PATH},
    {"disk /dev/example", "disk /srv/example", BOXASK_BAD_PATH},
    {"disk /dev/example", "disk /dev/../example", BOXASK_BAD_PATH},
    {"read /srv/factory\n", "read /\n", BOXASK_BAD_PATH},
    {"/run/example/way.sock", "/run/docker.sock", BOXASK_BAD_PATH},
    {"/run/example/way.sock", "/run/containerd/containerd.sock", BOXASK_BAD_PATH},
    {"/run/example/way.sock", "/run/podman/podman.sock", BOXASK_BAD_PATH},
    {"/run/example/way.sock", "/run/containerd/containerd.sock.ttrpc", BOXASK_BAD_PATH},
    {"/run/example/way.sock", "/run", BOXASK_BAD_PATH},
    {"/run/example/way.sock", "run/way.sock", BOXASK_BAD_PATH},
    {" /run/scratch\n", " run\n", BOXASK_BAD_PATH},
    {"user 1000", "user 0", BOXASK_BAD_NUMBER},
    {"scratch 1048576 ", "scratch 0 ", BOXASK_BAD_NUMBER},
    {"scratch 1048576 ", "scratch 9223372036854775808 ", BOXASK_BAD_NUMBER},
    {" /run/scratch\n", " /tmp\n", BOXASK_RESERVED_PLACE},
    {"start none factory-harvest ", "start none --rm ", BOXASK_BAD_WORD},
    {"factory-harvest agent@", "factory-harvest agent:latest@", BOXASK_BAD_IMAGE},
    {"offline /srv/factory/secrets\n", "offline /srv/factory/runs\n", BOXASK_TWICE},
    {"start none factory-harvest ", "start none factory-agent ", BOXASK_TWICE},
};

static const deep_row deep_rows[] = {
    {"offline /srv/factory/keep/secrets\n", "read /srv/factory/keep ", BOXASK_OTHER_FOLDER},
    {"offline /srv/factory/keep/secrets\n", "read /srv/factory/keep/open ", BOXASK_FINE},
    {"offline /srv/factory/keep/secrets\n", "read /srv/factory/kee ", BOXASK_FINE},
    {"read /srv/factory/runs/tools\n", "write /srv/factory/runs/tools ", BOXASK_OTHER_FOLDER},
    {"read /srv/factory/runs/tools\n", "write /srv/factory/runs/tools/x ", BOXASK_ONLY_READ},
};

static void t_what_has_no_form_is_refused(ctest_t *test) {
    for (size_t index = 0; index < ROWS(form_rows); index++) {
        CHECK(test, boxaskkit_with(text, boxaskkit_ask, form_rows[index].old, form_rows[index].next));
        CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(text)), form_rows[index].refusal);
        CHECK(test, memcmp(&ask, &no_ask, sizeof ask) == 0);
    }
}

static void t_what_stands_at_the_edge_is_allowed(ctest_t *test) {
    for (size_t index = 0; index < ROWS(edge_rows); index++) {
        CHECK(test, boxaskkit_with(text, boxaskkit_ask, edge_rows[index].old, edge_rows[index].next));
        CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(text)), edge_rows[index].refusal);
    }
}

static boxask_refusal long_refusal(core_str_t *value, size_t len) {
    core_str_t kept = *value;
    boxask_refusal refusal;
    *value = (core_str_t){long_text, len};
    refusal = boxask_judge(&ask, &policy);
    *value = kept;
    return refusal;
}

static void t_a_value_over_256_bytes_is_refused(ctest_t *test) {
    static const char digest[] = "@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c";
    CHECK_EQ_U64(test, boxask_policy_read(&policy, core_str_from_cstr(boxaskkit_policy)), BOXASK_FINE);
    CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(boxaskkit_ask)), BOXASK_FINE);
    memset(long_text, 'a', sizeof long_text);
    CHECK_EQ_U64(test, long_refusal(&ask.command[1], 256), BOXASK_FINE);
    CHECK_EQ_U64(test, long_refusal(&ask.command[1], 257), BOXASK_BAD_WORD);
    long_text[0] = '/';
    CHECK_EQ_U64(test, long_refusal(&ask.folders[0].into, 256), BOXASK_FINE);
    CHECK_EQ_U64(test, long_refusal(&ask.folders[0].into, 257), BOXASK_BAD_PATH);
    long_text[0] = 'a';
    memcpy(long_text + 256 - strlen(digest), digest, strlen(digest));
    CHECK_EQ_U64(test, long_refusal(&ask.image, 256), BOXASK_OTHER_IMAGE);
    memset(long_text, 'a', sizeof long_text);
    memcpy(long_text + 257 - strlen(digest), digest, strlen(digest));
    CHECK_EQ_U64(test, long_refusal(&ask.image, 257), BOXASK_BAD_IMAGE);
}

static void t_what_the_policy_does_not_name_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, boxask_policy_read(&policy, core_str_from_cstr(boxaskkit_policy)), BOXASK_FINE);
    CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(boxaskkit_ask)), BOXASK_FINE);
    CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_FINE);
    for (size_t index = 0; index < ROWS(judge_rows); index++) {
        CHECK(test, boxaskkit_with(text, boxaskkit_ask, judge_rows[index].old, judge_rows[index].next));
        CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(text)), BOXASK_FINE);
        CHECK_EQ_U64(test, boxask_judge(&ask, &policy), judge_rows[index].refusal);
    }
}

static void t_a_folder_that_holds_a_root_is_refused(ctest_t *test) {
    for (size_t index = 0; index < ROWS(deep_rows); index++) {
        CHECK(test, boxaskkit_with(deep_policy, boxaskkit_policy, "offline /srv/factory/secrets\n", deep_rows[index].root));
        CHECK_EQ_U64(test, boxask_policy_read(&policy, core_str_from_cstr(deep_policy)), BOXASK_FINE);
        CHECK(test, boxaskkit_with(text, boxaskkit_ask, "read /srv/factory/briefs/42 ", deep_rows[index].folder));
        CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(text)), BOXASK_FINE);
        CHECK_EQ_U64(test, boxask_judge(&ask, &policy), deep_rows[index].refusal);
    }
}

static void t_a_policy_with_a_mistake_allows_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(boxaskkit_ask)), BOXASK_FINE);
    for (size_t index = 0; index < ROWS(policy_rows); index++) {
        CHECK(test, boxaskkit_with(text, boxaskkit_policy, policy_rows[index].old, policy_rows[index].next));
        CHECK_EQ_U64(test, boxask_policy_read(&policy, core_str_from_cstr(text)), policy_rows[index].refusal);
        CHECK(test, memcmp(&policy, &no_policy, sizeof policy) == 0);
        CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_OTHER_IMAGE);
    }
}

static void t_a_place_of_the_scratch_disk_is_taken(ctest_t *test) {
    CHECK_EQ_U64(test, boxask_policy_read(&policy, core_str_from_cstr(boxaskkit_policy)), BOXASK_FINE);
    CHECK(test, boxaskkit_with(text, boxaskkit_ask, " /run/way.sock\nword factory-agent", " /run/scratch\nword factory-harvest"));
    CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(text)), BOXASK_FINE);
    CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_TWICE);
    ask.command[0] = core_str_from_cstr("factory-agent");
    CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_FINE);
}

static void t_an_offline_folder_goes_to_a_box_without_network(ctest_t *test) {
    CHECK_EQ_U64(test, boxask_policy_read(&policy, core_str_from_cstr(boxaskkit_policy)), BOXASK_FINE);
    CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(boxaskkit_ask)), BOXASK_FINE);
    ask.folders[1].from = core_str_from_cstr("/srv/factory/secrets/login");
    CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_ONLY_OFFLINE);
    ask.command[0] = core_str_from_cstr("factory-harvest");
    CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_FINE);
}

static void t_an_ask_filled_by_hand_is_checked_too(ctest_t *test) {
    static char list[BOXASK_TEXT + 1];
    CHECK_EQ_U64(test, boxask_policy_read(&policy, core_str_from_cstr(boxaskkit_policy)), BOXASK_FINE);
    CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(boxaskkit_ask)), BOXASK_FINE);
    ask.name = core_str_from_cstr("x\nuser 0");
    CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_BAD_NAME);
    CHECK_EQ_U64(test, boxask_write(list, &ask), 0);
    ask.folder_count = BOXASK_FOLDERS + 1;
    CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_TOO_MANY);
    ask.folder_count = 2;
    ask.socket_count = BOXASK_SOCKETS + 1;
    CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_TOO_MANY);
    ask.socket_count = 1;
    ask.command_count = BOXASK_COMMAND + 1;
    CHECK_EQ_U64(test, boxask_judge(&ask, &policy), BOXASK_TOO_MANY);
}

CTEST_SUITE("boxask_refusal",
            {"what_has_no_form_is_refused", t_what_has_no_form_is_refused},
            {"what_stands_at_the_edge_is_allowed", t_what_stands_at_the_edge_is_allowed},
            {"a_value_over_256_bytes_is_refused", t_a_value_over_256_bytes_is_refused},
            {"what_the_policy_does_not_name_is_refused", t_what_the_policy_does_not_name_is_refused},
            {"a_folder_that_holds_a_root_is_refused", t_a_folder_that_holds_a_root_is_refused},
            {"a_policy_with_a_mistake_allows_nothing", t_a_policy_with_a_mistake_allows_nothing},
            {"a_place_of_the_scratch_disk_is_taken", t_a_place_of_the_scratch_disk_is_taken},
            {"an_offline_folder_goes_to_a_box_without_network", t_an_offline_folder_goes_to_a_box_without_network},
            {"an_ask_filled_by_hand_is_checked_too", t_an_ask_filled_by_hand_is_checked_too})
