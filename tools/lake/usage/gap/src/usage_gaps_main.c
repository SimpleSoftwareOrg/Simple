#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "lib/base/core/parse.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "tools/lake/usage/gap/usage_gap.h"

enum {
    USAGE_GAPS_TEXT_BYTES = USAGE_OWNERS * USAGE_OWNER_LINE_BYTES + 1,
    USAGE_GAPS_ROWS_BYTES = 1048576,
    USAGE_GAPS_STATE_MODE = 0700
};

static usage_owners gaps_owners;
static usage_gap gaps_gap;
static char gaps_text[USAGE_GAPS_TEXT_BYTES];
static char gaps_rows[USAGE_GAPS_ROWS_BYTES];
static usage_gaps gaps_now;
static posix_fs_t gaps_state;

static usage_gaps_rc run_in(const char *directory) {
    usage_gaps_rc result;
    if (posix_fs_open(&gaps_state, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){directory, USAGE_GAPS_STATE_MODE}) != PORTS_KFS_OK) {
        return USAGE_GAPS_OUTPUT;
    }
    gaps_now.state = posix_fs_port(&gaps_state);
    gaps_now.owners = &gaps_owners;
    gaps_now.gap = &gaps_gap;
    gaps_now.text = gaps_text;
    gaps_now.text_bytes = sizeof gaps_text;
    gaps_now.rows = gaps_rows;
    gaps_now.rows_bytes = sizeof gaps_rows;
    result = usage_gaps_run(&gaps_now);
    posix_fs_close(&gaps_state);
    return result;
}

static bool read_now(const char *text) {
    uint64_t number = 0;
    if (!core_parse_u64(core_str_from_cstr(text), &number) || number > INT64_MAX) return false;
    gaps_now.now_ms = (int64_t)number;
    return true;
}

int main(int count, char **arguments) {
    static const char *const reasons[] = {
        "done", "bad arguments", "owners.tsv or limits.tsv cannot be read, is not valid or not in order",
        "answers.tsv is damaged or cannot be read", "", "a limit is full", "gaps.tsv cannot be written"};
    usage_gaps_rc result;
    if (count != 3 || !read_now(arguments[2])) {
        (void)fputs("usage: usage-gaps STATE_DIRECTORY NOW_MS\n", stderr);
        return USAGE_GAPS_USAGE;
    }
    result = run_in(arguments[1]);
    if (result == USAGE_GAPS_OK) {
        (void)fprintf(stderr, "outside %" PRIu64 "\n", gaps_gap.outside);
        return 0;
    }
    (void)fprintf(stderr, "usage-gaps: %s; gaps.tsv is as before\n", reasons[result]);
    if (result == USAGE_GAPS_TABLE) {
        (void)fprintf(stderr, "usage-gaps: owners line %" PRIu32 ", limits line %" PRIu64 "\n", gaps_owners.line, gaps_now.line);
    }
    return (int)result;
}
