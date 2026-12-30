#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/root/demo_root.h"
#include "ctest/ctest.h"
#include "lib/sim/hostsim/hostsim.h"
#include "tools/eventcopy/statesum/statesum.h"

static hostsim test_sim;
static statesum test_first;
static statesum test_second;

static bool worked(void) {
    return hostsim_start(&test_sim) == HOSTSIM_RUNNING && hostsim_settle(&test_sim) == HOSTSIM_RUNNING &&
           hostsim_stop(&test_sim) == ROOT_EXIT_OK;
}

static bool begun(void) {
    hostsim_config given = {.root = &demo_root_config};
    return hostsim_init(&test_sim, &given) && hostsim_serve_keys(&test_sim) == 1 && worked();
}

static bool summed(statesum *sum) {
    return statesum_run(sum, &demo_served_host, hostsim_files(&test_sim, HOSTSIM_PLACE_DATA));
}

static bool equal(void) {
    return memcmp(test_first.digest, test_second.digest, sizeof test_first.digest) == 0;
}

static void t_the_same_file_gives_the_same_digest(ctest_t *test) {
    CHECK(test, begun() && summed(&test_first));
    memset(&test_second, 0x5A, sizeof test_second);
    CHECK(test, summed(&test_second));
    CHECK(test, equal());
    CHECK(test, test_first.states > 1);
    CHECK(test, test_first.report.records > 0);
}

static void t_one_more_start_gives_another_digest(ctest_t *test) {
    CHECK(test, begun() && summed(&test_first));
    CHECK(test, worked() && summed(&test_second));
    CHECK(test, test_second.report.records > test_first.report.records);
    CHECK(test, !equal());
}

static void t_a_torn_end_is_counted_and_changes_no_state(ctest_t *test) {
    ports_kfs_t files;
    CHECK(test, begun() && summed(&test_first));
    files = hostsim_files(&test_sim, HOSTSIM_PLACE_DATA);
    CHECK(test, files.ops->append_sync(files.ctx, core_str_from_cstr("events.raw"), "torn", 4) == PORTS_KFS_OK);
    CHECK(test, summed(&test_second));
    CHECK_EQ_U64(test, test_second.report.torn_bytes, 4);
    CHECK(test, equal());
}

static void t_no_file_is_refused(ctest_t *test) {
    ports_kfs_t files;
    CHECK(test, begun());
    files = hostsim_files(&test_sim, HOSTSIM_PLACE_DATA);
    CHECK(test, files.ops->remove(files.ctx, core_str_from_cstr("events.raw")) == PORTS_KFS_OK);
    CHECK(test, !summed(&test_first));
}

static void t_the_line_names_every_figure(ctest_t *test) {
    static const char HEAD[] = "records=3 torn=4 skipped=5 states=6 digest=0a00";
    char room[STATESUM_LINE_BYTES];
    core_buf_t line;
    memset(&test_first, 0, sizeof test_first);
    test_first.report.records = 3;
    test_first.report.torn_bytes = 4;
    test_first.report.skipped = 5;
    test_first.states = 6;
    test_first.digest[0] = 10;
    CHECK(test, core_buf_init(&line, room, sizeof room) && statesum_say(&test_first, &line));
    CHECK(test, core_str_starts_with(core_buf_str(&line), core_str_from_cstr(HEAD)));
    CHECK_EQ_U64(test, core_buf_len(&line), sizeof HEAD - 1u + 60u);
}

CTEST_SUITE("statesum",
            {"the_same_file_gives_the_same_digest", t_the_same_file_gives_the_same_digest},
            {"one_more_start_gives_another_digest", t_one_more_start_gives_another_digest},
            {"a_torn_end_is_counted_and_changes_no_state", t_a_torn_end_is_counted_and_changes_no_state},
            {"no_file_is_refused", t_no_file_is_refused},
            {"the_line_names_every_figure", t_the_line_names_every_figure})
