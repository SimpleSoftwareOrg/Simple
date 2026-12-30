#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/lake/usage/against/usage_against.h"

enum { USAGE_AGAINST_TEXT_BYTES = 1048577, USAGE_AGAINST_STATE_MODE = 0700 };

_Static_assert(USAGE_AGAINST_LINES * USAGE_AGAINST_LINE_BYTES < USAGE_AGAINST_TEXT_BYTES, "the largest table fits");

static slotindex against_index;
static usage_against_group against_groups[USAGE_AGAINST_GROUPS];
static char against_text[USAGE_AGAINST_TEXT_BYTES];
static usage_against against_now;
static posix_fs_t against_state;

static usage_against_rc run_in(const char *directory) {
    usage_against_rc result;
    if (posix_fs_open(&against_state, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){directory, USAGE_AGAINST_STATE_MODE}) != PORTS_KFS_OK) {
        return USAGE_AGAINST_OUTPUT_FAILED;
    }
    against_now.state = posix_fs_port(&against_state);
    against_now.index = &against_index;
    against_now.groups = against_groups;
    against_now.capacity = USAGE_AGAINST_GROUPS;
    against_now.text = against_text;
    against_now.text_bytes = sizeof against_text;
    result = usage_against_run(&against_now);
    posix_fs_close(&against_state);
    return result;
}

static int say_words(const uint32_t *words) {
    (void)fprintf(stderr, "fits %" PRIu32 ", differs %" PRIu32 ", no-total %" PRIu32 ", not-counted %" PRIu32 "\n",
                  words[USAGE_AGAINST_FITS], words[USAGE_AGAINST_DIFFERS], words[USAGE_AGAINST_NO_TOTAL],
                  words[USAGE_AGAINST_NOT_COUNTED]);
    return 0;
}

int main(int count, char **arguments) {
    static const char *const reasons[] = {
        "done", "bad arguments", "theirs.tsv cannot be read or is not valid", "answers.tsv is damaged or cannot be read", "",
        "a limit is full", "against.tsv cannot be written"};
    usage_against_rc result;
    if (count != 3 || !eutime_day_from_text(core_str_from_cstr(arguments[2]), &against_now.first_day)) {
        (void)fputs("usage: usage-against STATE_DIRECTORY FIRST_DAY\n", stderr);
        return USAGE_AGAINST_USAGE;
    }
    result = run_in(arguments[1]);
    if (result == USAGE_AGAINST_OK) return say_words(against_now.words);
    (void)fprintf(stderr, "usage-against: %s; against.tsv is as before\n", reasons[result]);
    if (result == USAGE_AGAINST_TABLE) (void)fprintf(stderr, "usage-against: theirs line %" PRIu32 "\n", against_now.line);
    return (int)result;
}
