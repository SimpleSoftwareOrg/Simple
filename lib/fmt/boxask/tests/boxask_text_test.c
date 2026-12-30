#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/boxask/tests/boxaskkit.h"

typedef struct grown_row {
    const char *sample;
    const char *mark;
    const char *line;
    const char *tail;
    uint32_t fits;
} grown_row;

static char text[BOXASK_TEXT + 1];
static char filler[BOXASK_TEXT + 1];
static boxask ask;
static boxask_policy policy;

static const char start_tail[] = " agent@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c\n";

static const grown_row ask_rows[] = {
    {boxaskkit_ask, "socket ", "read /srv/factory/x /n/", "\n", 14},
    {boxaskkit_ask, "word ", "socket /run/s /n/", "\n", 3},
    {boxaskkit_ask, "end\n", "word w", "\n", 30},
};

static const grown_row policy_rows[] = {
    {boxaskkit_policy, "read ", "disk /dev/d", "\n", 3},
    {boxaskkit_policy, "socket ", "read /r", "\n", 13},
    {boxaskkit_policy, "start ", "socket /run/s", ".sock\n", 3},
    {boxaskkit_policy, "end\n", "start none p", start_tail, 6},
};

static core_str_t grown(const grown_row *row, uint32_t count) {
    core_str_t before;
    core_str_t after;
    core_buf_t into;
    if (!core_buf_init(&into, text, sizeof text)) return (core_str_t){0};
    if (!core_str_split_once(core_str_from_cstr(row->sample), core_str_from_cstr(row->mark), &before, &after)) return (core_str_t){0};
    core_buf_put_str(&into, before);
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_str(&into, core_str_from_cstr(row->line));
        core_buf_put_u64(&into, index);
        core_buf_put_str(&into, core_str_from_cstr(row->tail));
    }
    core_buf_put_str(&into, core_str_from_cstr(row->mark));
    core_buf_put_str(&into, after);
    return (core_str_t){text, core_buf_len(&into)};
}

static bool same(core_str_t given, const char *wanted) {
    return core_str_eq(given, core_str_from_cstr(wanted));
}

static void t_a_request_reads_back_equal(ctest_t *test) {
    CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(boxaskkit_ask)), BOXASK_FINE);
    CHECK(test, same(ask.name, "factory-42") && same(ask.image, boxaskkit_image));
    CHECK_EQ_U64(test, ask.numbers[BOXASK_USER], 1000);
    CHECK_EQ_U64(test, ask.numbers[BOXASK_GROUP], 1001);
    CHECK_EQ_U64(test, ask.numbers[BOXASK_PROCESSOR], 1500);
    CHECK_EQ_U64(test, ask.numbers[BOXASK_MEMORY], 4294967296);
    CHECK_EQ_U64(test, ask.numbers[BOXASK_OPERATIONS], 800);
    CHECK_EQ_U64(test, ask.numbers[BOXASK_PROCESSES], 256);
    CHECK_EQ_U64(test, ask.numbers[BOXASK_SECONDS], 3600);
    CHECK_EQ_U64(test, boxask_write(text, &ask), strlen(boxaskkit_ask));
    CHECK_EQ_STR(test, text, boxaskkit_ask);
}

static void t_folders_sockets_and_command_are_read(ctest_t *test) {
    CHECK_EQ_U64(test, boxask_read(&ask, core_str_from_cstr(boxaskkit_ask)), BOXASK_FINE);
    CHECK_EQ_U64(test, ask.folder_count, 2);
    CHECK(test, ask.folders[0].writable && same(ask.folders[0].from, "/srv/factory/runs/42") && same(ask.folders[0].into, "/work/repo"));
    CHECK(test, !ask.folders[1].writable && same(ask.folders[1].into, "/work/brief"));
    CHECK_EQ_U64(test, ask.socket_count, 1);
    CHECK(test, same(ask.sockets[0].from, "/run/example/way.sock") && same(ask.sockets[0].into, "/run/way.sock"));
    CHECK_EQ_U64(test, ask.command_count, 2);
    CHECK(test, same(ask.command[0], "factory-agent") && same(ask.command[1], "task.json"));
}

static void t_a_policy_is_read_in_full(ctest_t *test) {
    CHECK_EQ_U64(test, boxask_policy_read(&policy, core_str_from_cstr(boxaskkit_policy)), BOXASK_FINE);
    CHECK(test, same(policy.client, "/usr/bin/docker") && same(policy.disks[0], "/dev/example"));
    CHECK_EQ_U64(test, policy.numbers[BOXASK_SECONDS], 3600);
    CHECK_EQ_U64(test, policy.disk_count, 1);
    CHECK_EQ_U64(test, policy.root_count, 3);
    CHECK_EQ_U64(test, policy.roots[0].reach, BOXASK_READ);
    CHECK_EQ_U64(test, policy.roots[1].reach, BOXASK_WRITE);
    CHECK_EQ_U64(test, policy.roots[2].reach, BOXASK_OFFLINE);
    CHECK_EQ_U64(test, policy.socket_count, 1);
    CHECK_EQ_U64(test, policy.start_count, 2);
    CHECK(test, policy.starts[0].online && policy.starts[0].scratch_bytes == 0u);
    CHECK(test, !policy.starts[1].online && same(policy.starts[1].program, "factory-harvest"));
    CHECK(test, policy.starts[1].scratch_bytes == 1048576u && same(policy.starts[1].scratch, "/run/scratch"));
}

static void t_a_text_cut_at_any_byte_is_refused(ctest_t *test) {
    size_t accepted = 0;
    for (size_t len = 0; len < strlen(boxaskkit_ask); len++) {
        accepted += boxask_read(&ask, (core_str_t){boxaskkit_ask, len}) == BOXASK_FINE ? 1u : 0u;
    }
    for (size_t len = 0; len < strlen(boxaskkit_policy); len++) {
        accepted += boxask_policy_read(&policy, (core_str_t){boxaskkit_policy, len}) == BOXASK_FINE ? 1u : 0u;
    }
    CHECK_EQ_U64(test, accepted, 0);
}

static void t_a_text_over_16384_bytes_is_too_long(ctest_t *test) {
    memset(filler, ' ', sizeof filler);
    CHECK_EQ_U64(test, boxask_read(&ask, (core_str_t){filler, 16384}), BOXASK_NO_FORM);
    CHECK_EQ_U64(test, boxask_read(&ask, (core_str_t){filler, 16385}), BOXASK_TOO_LONG);
    CHECK_EQ_U64(test, boxask_policy_read(&policy, (core_str_t){filler, 16384}), BOXASK_NO_FORM);
    CHECK_EQ_U64(test, boxask_policy_read(&policy, (core_str_t){filler, 16385}), BOXASK_TOO_LONG);
}

static void t_one_line_too_many_is_refused(ctest_t *test) {
    for (size_t index = 0; index < sizeof ask_rows / sizeof ask_rows[0]; index++) {
        CHECK_EQ_U64(test, boxask_read(&ask, grown(&ask_rows[index], ask_rows[index].fits)), BOXASK_FINE);
        CHECK_EQ_U64(test, boxask_read(&ask, grown(&ask_rows[index], ask_rows[index].fits + 1u)), BOXASK_TOO_MANY);
    }
    for (size_t index = 0; index < sizeof policy_rows / sizeof policy_rows[0]; index++) {
        CHECK_EQ_U64(test, boxask_policy_read(&policy, grown(&policy_rows[index], policy_rows[index].fits)), BOXASK_FINE);
        CHECK_EQ_U64(test, boxask_policy_read(&policy, grown(&policy_rows[index], policy_rows[index].fits + 1u)), BOXASK_TOO_MANY);
    }
}

CTEST_SUITE("boxask_text",
            {"a_request_reads_back_equal", t_a_request_reads_back_equal},
            {"folders_sockets_and_command_are_read", t_folders_sockets_and_command_are_read},
            {"a_policy_is_read_in_full", t_a_policy_is_read_in_full},
            {"a_text_cut_at_any_byte_is_refused", t_a_text_cut_at_any_byte_is_refused},
            {"a_text_over_16384_bytes_is_too_long", t_a_text_over_16384_bytes_is_too_long},
            {"one_line_too_many_is_refused", t_one_line_too_many_is_refused})
