#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/projects/projects.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/mod/project/catalog/project_book.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"

enum { BOOK_FILE_MODE = 0600, BOOK_FILE_BYTES = 2048 };

static const char book_first[] =
    "project=1\nname=Clock\nrepository=someone/clock\nbranch=main\nlabel=ticking\nchecks=brief.md\nstarts=nobody\nrelease=none\n"
    "image=clock@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
static const char book_second[] =
    "project=2\nname=Kettle\nrepository=someone/kettle\nbranch=main\nlabel=boiling\nchecks=brief.md\nstarts=nobody\nrelease=none\n"
    "image=kettle@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
static const char book_newer[] =
    "project=2\nname=Kettle\nrepository=someone/kettle\nbranch=main\nlabel=boiling\nchecks=brief.md\nstarts=nobody\nrelease=none\n"
    "image=kettle@sha256:1123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
static const char book_moved[] =
    "project=2\nname=Kettle\nrepository=someone/teapot\nbranch=main\nlabel=boiling\nchecks=brief.md\nstarts=nobody\nrelease=none\n"
    "image=kettle@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char conf[BOOK_FILE_BYTES];

static bool prepare(void) {
    hostsim_config given = {.root = &factory_root_config};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    return procs_twin_use(&procs_world, &sim_host.clock) && hostsim_serve_keys(&sim_host) == 1;
}

static bool write_file(const char *second) {
    ports_kfs_t files = hostsim_files(&sim_host, ROOT_PLACE_DATA);
    core_buf_t text;
    (void)core_buf_init(&text, conf, sizeof conf);
    core_buf_put_str(&text, core_str_from_cstr(book_first));
    core_buf_put_str(&text, core_str_from_cstr(second));
    return files.ops->replace(files.ctx, core_str_from_cstr(projects_file), (ports_bytes_t){conf, core_buf_len(&text)}, BOOK_FILE_MODE) == PORTS_KFS_OK;
}

static bool starts(void) {
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    return hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static bool runs_once(void) {
    if (!starts() || hostsim_settle(&sim_host) != HOSTSIM_RUNNING) return false;
    return hostsim_stop(&sim_host) == ROOT_EXIT_OK;
}

static bool count_set(void *context, const rawfile_record *record) {
    uint32_t *count = context;
    if (record->head.kind == PROJECTS_SET) (*count)++;
    return true;
}

static uint32_t sets(void) {
    uint32_t count = 0;
    return hostsim_records(&sim_host, count_set, &count) == RAWFILE_OK ? count : UINT32_MAX;
}

static bool replays(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    return hostsim_replay(&sim_host, &report) == EVREPLAY_SAME;
}

static uint32_t version_of(uint32_t project) {
    uint32_t bytes = 0;
    const project_book *book = hostsim_state(&sim_host, FACTORY_TASK, "projects.book", &bytes);
    const project_row *row = book == NULL || bytes != sizeof *book ? NULL : project_find(book, project);
    return row == NULL ? 0u : row->facts.version;
}

static void t_a_start_writes_only_what_changed(ctest_t *test) {
    CHECK(test, prepare() && write_file(book_second));
    CHECK(test, runs_once());
    CHECK_EQ_U64(test, sets(), 2);
    CHECK(test, runs_once());
    CHECK_EQ_U64(test, sets(), 2);
    CHECK(test, write_file(book_newer) && runs_once());
    CHECK_EQ_U64(test, sets(), 3);
    CHECK(test, replays());
    CHECK(test, starts());
    CHECK_EQ_U64(test, version_of(1), 1);
    CHECK_EQ_U64(test, version_of(2), 2);
}

static void t_without_the_file_the_one_project_is_in_the_book(ctest_t *test) {
    CHECK(test, prepare() && runs_once() && runs_once());
    CHECK_EQ_U64(test, sets(), 1);
    CHECK(test, replays());
}

static void t_a_number_with_another_repository_stops_the_start(ctest_t *test) {
    CHECK(test, prepare() && write_file(book_second) && runs_once());
    CHECK(test, write_file(book_moved));
    CHECK(test, !starts());
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "project 2 does not fit the log: this number belongs to another repository for ever"), 1);
    CHECK_EQ_U64(test, sets(), 2);
}

CTEST_SUITE("factory_book", {"a_start_writes_only_what_changed", t_a_start_writes_only_what_changed},
            {"without_the_file_the_one_project_is_in_the_book", t_without_the_file_the_one_project_is_in_the_book},
            {"a_number_with_another_repository_stops_the_start", t_a_number_with_another_repository_stops_the_start})
