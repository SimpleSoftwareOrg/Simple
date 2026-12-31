#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/host/tests/next_kit.h"
#include "ctest/ctest.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/sim/simfs/simfs.h"

enum { LOOK = ROOTLOAD_LOOK_MS, FIRST_WAIT_MS = 10000, SECOND_WAIT_MS = 60000, FAR_MS = 200000 };
enum { PATH_BYTES = ROOTLOAD_SENTENCE_BYTES * 4, LOG_BYTES = 4096, MARK_FILES = 8, MARK_BYTES = 4096, MARK_ROOM = 8192, FOLDER_MODE = 0700 };

typedef enum {
    LOAD_PLACE_COUNT_ANSWER = 0,
    LOAD_PLACE_COUNT_MARK,
    LOAD_PLACE_BEGIN_MISSING,
    LOAD_PLACE_TURN_COPY,
    LOAD_PLACE_COUNT
} load_place;

typedef struct load_row {
    load_place place;
    const char *name;
} load_row;

static const load_row load_rows[LOAD_PLACE_COUNT] = {
    {LOAD_PLACE_COUNT_ANSWER, "count_answer"},
    {LOAD_PLACE_COUNT_MARK, "count_mark"},
    {LOAD_PLACE_BEGIN_MISSING, "begin_missing"},
    {LOAD_PLACE_TURN_COPY, "turn_copy"},
};

_Static_assert(sizeof load_rows / sizeof load_rows[0] == LOAD_PLACE_COUNT, "every loader place has a row");

static char mark_path[PATH_BYTES];
static char log_text[LOG_BYTES];
static int saved_stderr;
static int log_pipe[2];
static simfs_t mark_fs;
static simfs_watch mark_watch;
_Alignas(16) static unsigned char mark_room[MARK_ROOM];

static order_kit_file file_a(uint32_t number) {
    return (order_kit_file){.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = number};
}

static order_kit_file file_b(uint32_t number) {
    return (order_kit_file){.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = number};
}

static void start_log(void) {
    saved_stderr = dup(STDERR_FILENO);
    (void)snprintf(mark_path, sizeof mark_path, "%s/application.try", order_kit_folder);
    if (pipe(log_pipe) == 0 && dup2(log_pipe[1], STDERR_FILENO) >= 0) {
        memset(log_text, 0, sizeof log_text);
    }
}

static uint32_t end_log(void) {
    ssize_t got = 0;
    uint32_t lines = 0;
    (void)fflush(stderr);
    if (saved_stderr >= 0) (void)dup2(saved_stderr, STDERR_FILENO);
    if (saved_stderr >= 0) (void)close(saved_stderr);
    if (log_pipe[1] >= 0) (void)close(log_pipe[1]);
    if (log_pipe[0] >= 0) got = read(log_pipe[0], log_text, sizeof log_text - 1u);
    if (log_pipe[0] >= 0) (void)close(log_pipe[0]);
    for (ssize_t index = 0; index < got; index++) lines += log_text[index] == '\n' ? 1u : 0u;
    return lines;
}

static void clear_fault(void) {
    simfs_watch_set(&mark_fs, NULL);
    (void)next_kit_let_write(true);
    (void)rmdir(mark_path);
}

static bool started_with_a(void) {
    clear_fault();
    return order_kit_give(file_a(1)) && strcmp(next_kit_start(), "started") == 0 && next_kit_look(LOOK) == ROOTSWAP_NOTHING;
}

static bool arm_fault(load_place place, uint32_t number) {
    if (place == LOAD_PLACE_COUNT_ANSWER) return order_kit_give(file_b(number)) && next_kit_let_write(false);
    if (place == LOAD_PLACE_COUNT_MARK) return order_kit_give(file_b(number));
    if (place == LOAD_PLACE_BEGIN_MISSING) return order_kit_give_without_file(file_b(number));
    return order_kit_give(file_b(number));
}

static bool seed_mark_fs(void) {
    static posix_fs_t files;
    static char answer[ROOTANSWER_TEXT_BYTES];
    const simfs_storage storage = {mark_room, sizeof mark_room};
    size_t length = 0;
    posix_fs_close(&files);
    if (posix_fs_open(&files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){order_kit_folder, FOLDER_MODE}) != PORTS_KFS_OK) return false;
    if (posix_fs_ops.read_all(&files, core_str_from_cstr("application"), (ports_room_t){answer, sizeof answer}, &length) != PORTS_KFS_OK) return false;
    if (simfs_storage_bytes(MARK_FILES, MARK_BYTES) > sizeof mark_room || !simfs_init(&mark_fs, storage, MARK_FILES, MARK_BYTES)) return false;
    if (simfs_append_sync(&mark_fs, core_str_from_cstr("application"), answer, length) != PORTS_KFS_OK) return false;
    mark_watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REPLACE, .fail_at = 1, .name_len = sizeof "application.try" - 1u, .no_space = true};
    simfs_watch_set(&mark_fs, &mark_watch);
    return true;
}

static rootswap_found run_with_mark(uint64_t now_ms) {
    const rootswap_port port = rootload_next_port(&next_kit);
    const root_config *config = NULL;
    ports_kfs_t data;
    rootswap_sight sight;
    rootswap_found found;
    if (!seed_mark_fs()) return ROOTSWAP_NOTHING;
    data = simfs_port(&mark_fs);
    sight = (rootswap_sight){.now_ms = now_ms, .skipped = next_kit_skipped, .data = &data};
    found = port.look(port.context, &sight, &config);
    while (found == ROOTSWAP_GOING) found = port.look(port.context, &sight, &config);
    return found;
}

static void close_copy_once(load_place *place) {
    const uint8_t other = rootload_other(&next_kit);
    if (*place != LOAD_PLACE_TURN_COPY || next_kit.work != ROOTLOAD_READS) return;
    if (next_kit.files[other].file.copy >= 0) (void)close(next_kit.files[other].file.copy);
    next_kit.files[other].file.copy = -1;
    *place = LOAD_PLACE_COUNT;
}

static rootswap_found run_one(load_place place, uint64_t now_ms) {
    rootswap_found found;
    if (place == LOAD_PLACE_COUNT_MARK) return run_with_mark(now_ms);
    found = next_kit_look_once(now_ms);
    while (found == ROOTSWAP_GOING) {
        close_copy_once(&place);
        found = next_kit_look_once(now_ms);
    }
    return found;
}

static void check_once(ctest_t *test, const load_row *row) {
    uint32_t lines;
    CHECK(test, started_with_a() && arm_fault(row->place, 2));
    start_log();
    CHECK_EQ_I64(test, run_one(row->place, 2 * LOOK), ROOTSWAP_NOTHING);
    CHECK(test, next_kit.plan.answer.state == ROOTANSWER_TRYING && next_kit.plan.after == 1);
    clear_fault();
    CHECK(test, order_kit_give(file_b(2)) && next_kit_look(2 * LOOK + FIRST_WAIT_MS - LOOK) == ROOTSWAP_NOTHING);
    CHECK_EQ_I64(test, next_kit_look(2 * LOOK + FIRST_WAIT_MS), ROOTSWAP_FOUND);
    lines = end_log();
    CHECK(test, lines <= 5);
}

static void check_always(ctest_t *test, const load_row *row) {
    const uint64_t times[] = {2 * LOOK, 2 * LOOK + FIRST_WAIT_MS, 2 * LOOK + FIRST_WAIT_MS + SECOND_WAIT_MS};
    uint32_t lines;
    CHECK(test, started_with_a() && arm_fault(row->place, 2));
    start_log();
    CHECK_EQ_I64(test, run_one(row->place, times[0]), ROOTSWAP_NOTHING);
    CHECK_EQ_U64(test, next_kit.retry.next_ms, times[0] + FIRST_WAIT_MS);
    CHECK_EQ_I64(test, run_one(row->place, times[1]), ROOTSWAP_NOTHING);
    CHECK_EQ_U64(test, next_kit.retry.next_ms, times[1] + SECOND_WAIT_MS);
    CHECK_EQ_I64(test, run_one(row->place, times[2]), ROOTSWAP_NOTHING);
    CHECK(test, next_kit.plan.answer.state == ROOTANSWER_WAITS && next_kit.plan.answer.sentence[0] != '\0');
    CHECK_EQ_I64(test, run_one(row->place, 2 * LOOK + FAR_MS), ROOTSWAP_NOTHING);
    clear_fault();
    CHECK(test, order_kit_give(file_b(3)) && next_kit_look(2 * LOOK + FAR_MS + LOOK) == ROOTSWAP_FOUND);
    lines = end_log();
    CHECK(test, lines <= 5);
}

static void t_every_loader_place_passes_when_it_fails_once(ctest_t *test) {
    for (size_t index = 0; index < LOAD_PLACE_COUNT; index++) check_once(test, &load_rows[index]);
}

static void t_every_loader_place_waits_when_it_fails_always(ctest_t *test) {
    for (size_t index = 0; index < LOAD_PLACE_COUNT; index++) check_always(test, &load_rows[index]);
}

static void t_loader_and_exchange_share_one_retry_budget(ctest_t *test) {
    const rootswap_port port = rootload_next_port(&next_kit);
    bool began = false;
    CHECK(test, started_with_a() && arm_fault(LOAD_PLACE_BEGIN_MISSING, 2) && port.retry == &next_kit.retry);
    CHECK(test, run_one(LOAD_PLACE_BEGIN_MISSING, 2 * LOOK) == ROOTSWAP_NOTHING && order_kit_give(file_b(2)));
    CHECK(test, !rootswap_retry_fail(port.retry, 2 * LOOK + FIRST_WAIT_MS, &began) && port.retry->failures == 2u);
    CHECK(test, next_kit_look(2 * LOOK + FIRST_WAIT_MS + SECOND_WAIT_MS - LOOK) == ROOTSWAP_NOTHING);
}

static void t_has_it_with_unwritable_answer_logs_once(ctest_t *test) {
    uint32_t lines;
    CHECK(test, started_with_a() && order_kit_give(file_a(2)) && next_kit_let_write(false));
    start_log();
    for (uint32_t step = 2; step <= 6; step++) CHECK_EQ_I64(test, next_kit_look(step * LOOK), ROOTSWAP_NOTHING);
    lines = end_log();
    clear_fault();
    CHECK_EQ_U64(test, lines, 1);
}

CTEST_SUITE("retry",
            {"every_loader_place_passes_when_it_fails_once", t_every_loader_place_passes_when_it_fails_once},
            {"every_loader_place_waits_when_it_fails_always", t_every_loader_place_waits_when_it_fails_always},
            {"loader_and_exchange_share_one_retry_budget", t_loader_and_exchange_share_one_retry_budget},
            {"has_it_with_unwritable_answer_logs_once", t_has_it_with_unwritable_answer_logs_once})
