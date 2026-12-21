#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/mod/proc/catalog/proc_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t proc_lock_count(const char *line) {
    size_t found = 0u;
    size_t length = strlen(line);
    for (size_t pos = 0u; pos + length <= proc_lock_len; pos++) {
        bool starts = pos == 0u || proc_lock[pos - 1u] == '\n';
        if (starts && memcmp(proc_lock + pos, line, length) == 0) {
            found++;
        }
    }
    return found;
}

static void t_proc_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&proc_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_proc_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&proc_library, proc_lock, proc_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_proc_lock_names_every_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, proc_library.name, "proc");
    CHECK_EQ_U64(test, proc_library.scope, 16u);
    CHECK_EQ_U64(test, proc_library.entry_count, 9u);
    CHECK_EQ_U64(test, proc_lock_count("lock 1 proc library\n"), 1u);
    CHECK_EQ_U64(test, proc_lock_count("0 proc.start_wanted "), 1u);
    CHECK_EQ_U64(test, proc_lock_count("1 proc.started "), 1u);
    CHECK_EQ_U64(test, proc_lock_count("2 proc.output_stored "), 1u);
    CHECK_EQ_U64(test, proc_lock_count("3 proc.exited "), 1u);
    CHECK_EQ_U64(test, proc_lock_count("4 proc.kill_wanted "), 1u);
    CHECK_EQ_U64(test, proc_lock_count("5 proc.killed "), 1u);
    CHECK_EQ_U64(test, proc_lock_count("6 proc.timed_out "), 1u);
    CHECK_EQ_U64(test, proc_lock_count("7 proc.unknown "), 1u);
    CHECK_EQ_U64(test, proc_lock_count("8 proc.start_refused "), 1u);
    CHECK_EQ_U64(test, proc_lock_count("head 9 "), 1u);
}

static void t_start_wanted_tail_fits_one_event(ctest_t *test) {
    CHECK_EQ_U64(test, proc_start_wanted_entry.tail_max_bytes,
                 PROC_PROGRAM_BYTES_MAX + PROC_CWD_BYTES_MAX + PROC_CRED_REF_BYTES_MAX + PROC_ARGS_BYTES_MAX);
    CHECK_EQ_U64(test, 32u + PROC_START_WANTED_BYTES + proc_start_wanted_entry.tail_max_bytes, 65536u);
}

CTEST_SUITE("proc_lock",
            {"proc_catalog_layout_holds", t_proc_catalog_layout_holds},
            {"proc_lock_matches_catalog", t_proc_lock_matches_catalog},
            {"proc_lock_names_every_entry_once", t_proc_lock_names_every_entry_once},
            {"start_wanted_tail_fits_one_event", t_start_wanted_tail_fits_one_event})
