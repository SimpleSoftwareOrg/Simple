#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/rt/evfollow/evfollow.h"
#include "lib/rt/evfollow/tests/evfollow_kit.h"
#include "lib/sim/stepdisk/stepdisk.h"

enum {
    PROCESS_GROUPS = 10000,
    PROCESS_FAILS_EACH = 100,
    PROCESS_RECORDS_MOST = 3 * PROCESS_GROUPS,
    PROCESS_OTHER_SEQ = 1000000,
    PROCESS_NAP_MS = 1
};

typedef struct process_log {
    uint64_t seqs[PROCESS_RECORDS_MOST];
    uint32_t count;
} process_log;

static stepdisk g_disk;
static rawfile g_writer;
static rawfile_guard g_guard;
static evfollow g_reader;
static process_log g_followed;
static process_log g_stored;

static bool keep_seq(void *context, const rawfile_record *record) {
    process_log *log = context;
    if (log->count >= PROCESS_RECORDS_MOST) return false;
    log->seqs[log->count] = record->head.seq;
    log->count++;
    return true;
}

static void nap(void) {
    (void)poll(NULL, 0, PROCESS_NAP_MS);
}

static const stepdisk_ops nap_ops = {.call = nap};

static bool write_group(uint32_t index) {
    uint64_t seq = (uint64_t)index * 3u + 1u;
    uint32_t count = 1u + index % 3u;
    if (index % PROCESS_FAILS_EACH == 0) {
        stepdisk_fail_sync(&g_disk, 2, &nap_ops);
        if (evfollow_kit_commit_events(&g_writer, seq + PROCESS_OTHER_SEQ, count, EVFOLLOW_KIT_PAYLOAD)) return false;
        if (!evfollow_kit_open_writer(&g_writer, &g_guard)) return false;
    }
    return evfollow_kit_commit_events(&g_writer, seq, count, EVFOLLOW_KIT_PAYLOAD);
}

static bool write_groups(void) {
    uint32_t index;
    if (!evfollow_kit_open_writer(&g_writer, &g_guard)) return false;
    for (index = 0; index < PROCESS_GROUPS; index++) {
        if (!write_group(index)) return false;
    }
    return true;
}

static const evfollow_visit_ops process_visit_ops = {.call = keep_seq};

static bool follow_once(bool *news) {
    evfollow_visit visit = {&process_visit_ops, &g_followed};
    uint64_t groups = 0;
    evfollow_rc result = evfollow_read(&g_reader, NULL, visit, &groups);
    *news = groups != 0 || result == EVFOLLOW_TAKEN_BACK;
    if (result != EVFOLLOW_TAKEN_BACK) return result == EVFOLLOW_NONE;
    g_followed.count = 0;
    return evfollow_kit_open_reader(&g_reader, NULL);
}

static bool ended_well(int status) {
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool follow_until_the_end(pid_t child, int *status) {
    bool ended = false;
    bool news = true;
    while (!ended || news) {
        if (!ended) ended = waitpid(child, status, WNOHANG) == child;
        if (!follow_once(&news)) break;
        if (!news && !ended) nap();
    }
    if (!ended) (void)waitpid(child, status, 0);
    return ended && !news;
}

static void check_against_the_file(ctest_t *test) {
    evfollow_visit stored = {&process_visit_ops, &g_stored};
    rawfile_opened opened;
    CHECK_EQ_U64(test, evfollow_kit_read_whole(stored, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.groups, PROCESS_GROUPS);
    CHECK_EQ_U64(test, evfollow_at(&g_reader).group, PROCESS_GROUPS);
    CHECK_EQ_U64(test, g_followed.count, g_stored.count);
    CHECK(test, memcmp(g_followed.seqs, g_stored.seqs, sizeof g_stored.seqs[0] * g_stored.count) == 0);
}

static void make_empty_file(ctest_t *test) {
    CHECK(test, evfollow_kit_start(1));
    CHECK(test, stepdisk_open(&g_disk));
    evfollow_kit_use(stepdisk_port(&g_disk));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
}

static void t_two_processes_follow_ten_thousand_groups(ctest_t *test) {
    int status = 0;
    pid_t child;
    make_empty_file(test);
    child = fork();
    if (child == 0) _exit(write_groups() ? 0 : 1);
    CHECK(test, child > 0);
    CHECK(test, follow_until_the_end(child, &status));
    CHECK(test, ended_well(status));
    check_against_the_file(test);
    CHECK(test, stepdisk_close(&g_disk));
}

CTEST_SUITE("evfollow_process",
            {"two_processes_follow_ten_thousand_groups", t_two_processes_follow_ten_thousand_groups})
