#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/measure/file/tests/measurekit.h"

enum { TEST_SECONDS = 60, TEST_STEPS_MOST = 200 };

static const char past[] = "m-20251201T100000-1.raw";
static measurekit_run run;

static int64_t border(void) {
    return measurekit_noon() + MEASUREKIT_HOUR_MS - 30 * MEASUREKIT_SECOND_MS;
}

static ports_kfs_t older_start(void) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_open(&run, folder, measurekit_noon());
    measurekit_second(&run, measurekit_noon());
    measurefile_close(&run.file);
    measurekit_remember();
    measurekit_put(past, "past its end date");
    return folder;
}

static uint64_t write_until_dead(ports_kfs_t folder, uint64_t step) {
    uint64_t finished = 0;
    measurekit_open(&run, folder, border());
    measurekit_fault(SIMFS_FAULT_DIE, step);
    for (int64_t second = 0; second < TEST_SECONDS; second++) {
        measurekit_second(&run, border() + second * MEASUREKIT_SECOND_MS);
        if (run.file.lost == 0u) finished = run.given - run.file.said;
    }
    return finished;
}

static bool died_at(ctest_t *test, uint64_t step) {
    ports_kfs_t folder = older_start();
    uint64_t finished = write_until_dead(folder, step);
    bool died = measurekit_is_dead();
    uint32_t next;
    measurekit_revive();
    CHECK(test, died || !measurekit_has(past));
    CHECK(test, measurekit_unchanged());
    CHECK_EQ_U64(test, measurekit_read(folder, 2).wrong, 0);
    CHECK(test, measurekit_read(folder, 2).said >= finished);
    next = measurekit_read(folder, 2).files > 0u ? 3u : 2u;
    measurekit_open(&run, folder, border() + 2 * MEASUREKIT_MINUTE_MS);
    measurekit_second(&run, border() + 2 * MEASUREKIT_MINUTE_MS);
    measurefile_close(&run.file);
    CHECK_EQ_U64(test, run.file.start, next);
    CHECK(test, measurekit_unchanged() && run.file.lost == 0u && measurekit_balanced(&run, folder));
    return died;
}

static void t_a_crash_at_every_step_harms_no_older_file(ctest_t *test) {
    uint64_t step = 1;
    while (step < TEST_STEPS_MOST && died_at(test, step)) step++;
    CHECK(test, step > 20u && step < TEST_STEPS_MOST);
}

CTEST_SUITE("measurefile_crash", {"a_crash_at_every_step_harms_no_older_file", t_a_crash_at_every_step_harms_no_older_file})
