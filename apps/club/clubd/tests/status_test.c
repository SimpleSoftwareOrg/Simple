#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_states.h"
#include "apps/club/clubd/clubd_status.h"
#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"
#include "systems/outside/shared/outside_status/outside_status.h"

enum { SAID_MAX = 8, SAID_BYTES = 192, NAMES_MAX = 32, FILE_ROOM = 8388608, TORN_BYTES = 5 };

static const char MISSING_PREFIX[] = "clubd status: cannot read the event file: replay result ";
static const char *const SYSTEM_NAMES[4] = {"pos", "access", "website", "viva"};

static char said[SAID_MAX][SAID_BYTES];
static uint32_t said_count;
static uint32_t said_errors;
static bool sink_open;
static unsigned char before_bytes[FILE_ROOM];
static unsigned char after_bytes[FILE_ROOM];

static bool collect(void *context, core_str_t text) {
    (void)context;
    if (!sink_open || said_count >= SAID_MAX || text.len >= SAID_BYTES) return false;
    memcpy(said[said_count], text.ptr, text.len);
    said[said_count][text.len] = '\0';
    said_count++;
    return true;
}

static void collect_line(void *context, clubd_line *line) {
    line->lost = !collect(context, line->text);
    if (line->error && !line->lost) said_errors++;
}

static const clubd_status_sink_ops collect_sink_ops = {collect_line};

static int32_t run_status(void) {
    evreplay_report report;
    memset(said, 0, sizeof said);
    said_count = 0;
    said_errors = 0;
    return clubd_status_print(hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA), (clubd_status_sink){NULL, &collect_sink_ops}, &report);
}

static bool serve_and_stop(outside_status_status *live) {
    uint32_t bytes = 0;
    const void *state;
    if (!clubd_kit_serving() || !kit_declared()) return false;
    state = hostsim_state(&clubd_kit_sim, CLUB_OUTSIDE, "outside.status", &bytes);
    if (state == NULL || bytes != sizeof *live) return false;
    memcpy(live, state, sizeof *live);
    return clubd_kit_stopped();
}

static void expected_line(char *line, unsigned adapter, const outside_status_adapter *status) {
    snprintf(line, SAID_BYTES, "pull system=%s last_ok_utc=%lld last_failure_utc=%lld outcome=%u running=%u",
             SYSTEM_NAMES[adapter], (long long)status->last_ok_s, (long long)status->last_failure_s,
             (unsigned)status->last_outcome, status->call != 0 ? 1u : 0u);
}

static void t_prints_each_systems_last_pull_as_the_server_folded_it(ctest_t *test) {
    static outside_status_status live;
    char line[SAID_BYTES];
    sink_open = true;
    CHECK(test, serve_and_stop(&live));
    CHECK(test, live.adapters[1].last_ok_s > 0);
    CHECK_EQ_I64(test, run_status(), 0);
    CHECK_EQ_U64(test, said_count, 5);
    CHECK_EQ_U64(test, said_errors, 0);
    CHECK(test, strncmp(said[0], "replay records=", 15) == 0);
    CHECK(test, strstr(said[0], " torn_bytes=0") != NULL);
    for (unsigned adapter = 0; adapter < 4; adapter++) {
        expected_line(line, adapter, &live.adapters[adapter]);
        CHECK_EQ_STR(test, said[adapter + 1u], line);
    }
    CHECK(test, strstr(said[1], "pull system=pos last_ok_utc=0 ") == said[1]);
    CHECK(test, strstr(said[2], "pull system=access last_ok_utc=0 ") == NULL);
    CHECK(test, strstr(said[4], "pull system=viva last_ok_utc=0 ") == said[4]);
}

static uint32_t listed(ports_kfs_dirent_t *names, uint32_t capacity) {
    ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA);
    uint32_t count = 0;
    bool more = false;
    if (files.ops->list(files.ctx, core_str_from_cstr(""), (ports_kfs_page_t){names, capacity, &count, &more}) != PORTS_KFS_OK || more) return 0;
    return count;
}

static bool read_events(unsigned char *bytes, size_t *size) {
    ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA);
    return files.ops->read_all(files.ctx, core_str_from_cstr("events.raw"), (ports_room_t){bytes, FILE_ROOM}, size) == PORTS_KFS_OK;
}

static void t_never_writes_the_data_directory(ctest_t *test) {
    static ports_kfs_dirent_t before[NAMES_MAX];
    static ports_kfs_dirent_t after[NAMES_MAX];
    outside_status_status live;
    size_t before_size = 0;
    size_t after_size = 0;
    uint32_t count;
    sink_open = true;
    CHECK(test, serve_and_stop(&live));
    count = listed(before, NAMES_MAX);
    CHECK(test, count > 0);
    CHECK(test, read_events(before_bytes, &before_size));
    CHECK_EQ_I64(test, run_status(), 0);
    CHECK_EQ_U64(test, listed(after, NAMES_MAX), count);
    CHECK(test, memcmp(before, after, count * sizeof before[0]) == 0);
    CHECK(test, read_events(after_bytes, &after_size));
    CHECK_EQ_U64(test, after_size, before_size);
    CHECK(test, memcmp(before_bytes, after_bytes, before_size) == 0);
}

static void t_reports_a_torn_tail_and_keeps_it(ctest_t *test) {
    static const char torn[TORN_BYTES] = {1, 2, 3, 4, 5};
    outside_status_status live;
    ports_kfs_t files;
    size_t before_size = 0;
    size_t after_size = 0;
    sink_open = true;
    CHECK(test, serve_and_stop(&live));
    files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA);
    CHECK(test, files.ops->append_sync(files.ctx, core_str_from_cstr("events.raw"), torn, sizeof torn) == PORTS_KFS_OK);
    CHECK(test, read_events(before_bytes, &before_size));
    CHECK_EQ_I64(test, run_status(), 0);
    CHECK(test, strstr(said[0], " torn_bytes=5") != NULL);
    CHECK(test, read_events(after_bytes, &after_size));
    CHECK_EQ_U64(test, after_size, before_size);
}

static void t_a_missing_event_file_is_a_failure(ctest_t *test) {
    sink_open = true;
    CHECK(test, kit_ready(NULL));
    CHECK(test, !kit_data_has("events.raw"));
    CHECK_EQ_I64(test, run_status(), 1);
    CHECK_EQ_U64(test, said_count, 1);
    CHECK_EQ_U64(test, said_errors, 1);
    CHECK(test, strncmp(said[0], MISSING_PREFIX, sizeof MISSING_PREFIX - 1u) == 0);
    CHECK(test, !kit_data_has("events.raw"));
}

static void t_a_sink_that_refuses_a_line_is_a_failure(ctest_t *test) {
    outside_status_status live;
    sink_open = true;
    CHECK(test, serve_and_stop(&live));
    sink_open = false;
    CHECK_EQ_I64(test, run_status(), 1);
    CHECK_EQ_U64(test, said_count, 0);
    sink_open = true;
}

static int dumpable;

static int32_t dispatch(const char *first, const char *second, const char *third, const char *fourth) {
    static char words[5][64];
    static char *given[5];
    const char *wanted[5] = {"clubd", first, second, third, fourth};
    int32_t count = 0;
    int32_t code;
    while (count < 5 && wanted[count] != NULL) {
        snprintf(words[count], sizeof words[count], "%s", wanted[count]);
        given[count] = words[count];
        count++;
    }
    code = clubd_dispatch(count, given);
    dumpable = prctl(PR_GET_DUMPABLE);
    return prctl(PR_SET_DUMPABLE, 1UL, 0UL, 0UL, 0UL) == 0 ? code : -1;
}

static void t_odd_status_command_lines_are_usage(ctest_t *test) {
    CHECK_EQ_I64(test, dispatch("status", NULL, NULL, NULL), 2);
    CHECK_EQ_I64(test, dispatch("status", "--dir", NULL, NULL), 2);
    CHECK_EQ_I64(test, dispatch("status", "--dir", "", NULL), 2);
    CHECK_EQ_I64(test, dispatch("status", "--port", "/srv/clubd", NULL), 2);
    CHECK_EQ_I64(test, dispatch("status", "--dir", "/srv/clubd", "extra"), 2);
    CHECK_EQ_I64(test, dispatch("statu", "--dir", "/srv/clubd", NULL), 2);
    CHECK_EQ_STR(test, clubd_status_usage, "usage: clubd status --dir D");
}

static void t_the_servers_memory_is_closed_before_anything_is_read(ctest_t *test) {
    CHECK_EQ_I64(test, prctl(PR_GET_DUMPABLE), 1);
    CHECK_EQ_I64(test, dispatch("status", NULL, NULL, NULL), 2);
    CHECK_EQ_I64(test, dumpable, 1);
    CHECK_EQ_I64(test, dispatch("serve", "--port", NULL, NULL), 2);
    CHECK_EQ_I64(test, dumpable, 0);
    CHECK_EQ_I64(test, prctl(PR_GET_DUMPABLE), 1);
}

static void t_odd_states_command_lines_are_usage(ctest_t *test) {
    CHECK_EQ_I64(test, dispatch("states", NULL, NULL, NULL), 2);
    CHECK_EQ_I64(test, dispatch("states", "--dir", "", NULL), 2);
    CHECK_EQ_I64(test, dispatch("states", "--port", "/srv/clubd", NULL), 2);
    CHECK_EQ_I64(test, dispatch("states", "--dir", "/srv/clubd", "extra"), 2);
    CHECK_EQ_I64(test, dispatch("states", "--dir", "/proc/clubd-states-missing", NULL), 1);
    CHECK_EQ_STR(test, clubd_states_usage, "usage: clubd states --dir D");
}

static void t_a_missing_directory_is_a_failure_and_not_made(ctest_t *test) {
    CHECK_EQ_I64(test, dispatch("status", "--dir", "/proc/clubd-status-missing", NULL), 1);
    CHECK_EQ_I64(test, dispatch("status", "--dir", "/proc/clubd-status-missing/deeper", NULL), 1);
}

static void t_the_read_only_table_refuses_every_change(ctest_t *test) {
    posix_fs_sys_t table = clubd_status_table();
    CHECK_EQ_I64(test, table.mkdir(NULL, "made", 0700), -30);
    CHECK_EQ_I64(test, table.write(NULL, -1, "byte", 1), -30);
    CHECK_EQ_I64(test, table.ftruncate(NULL, -1, 0), -30);
    CHECK_EQ_I64(test, table.fchmod(NULL, -1, 0600), -30);
    CHECK_EQ_I64(test, table.renameat(NULL, -1, "from", "into"), -30);
    CHECK_EQ_I64(test, table.unlinkat(NULL, -1, "made"), -30);
    CHECK(test, table.openat == posix_fs_sys_libc.openat);
    CHECK(test, table.read == posix_fs_sys_libc.read && table.pread == posix_fs_sys_libc.pread);
    CHECK(test, table.open_dir == posix_fs_sys_libc.open_dir && table.close == posix_fs_sys_libc.close);
    CHECK_EQ_I64(test, -EROFS, -30);
}

CTEST_SUITE("clubd_status", {"prints_each_systems_last_pull_as_the_server_folded_it", t_prints_each_systems_last_pull_as_the_server_folded_it},
            {"the_servers_memory_is_closed_before_anything_is_read", t_the_servers_memory_is_closed_before_anything_is_read},
            {"never_writes_the_data_directory", t_never_writes_the_data_directory},
            {"reports_a_torn_tail_and_keeps_it", t_reports_a_torn_tail_and_keeps_it},
            {"a_missing_event_file_is_a_failure", t_a_missing_event_file_is_a_failure},
            {"a_sink_that_refuses_a_line_is_a_failure", t_a_sink_that_refuses_a_line_is_a_failure},
            {"odd_status_command_lines_are_usage", t_odd_status_command_lines_are_usage},
            {"odd_states_command_lines_are_usage", t_odd_states_command_lines_are_usage},
            {"a_missing_directory_is_a_failure_and_not_made", t_a_missing_directory_is_a_failure_and_not_made},
            {"the_read_only_table_refuses_every_change", t_the_read_only_table_refuses_every_change})
