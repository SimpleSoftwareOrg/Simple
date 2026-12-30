#include "apps/club/clubd/clubd_words.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_status.h"
#include "tools/fill/fill.h"
#include "tools/lake/names/lakenames_program.h"

enum { ALONE = 2 };

static const char NAMES[] = "names";

const char clubd_names_folder[] = "apps/club/app";

static int32_t fill_of(ports_kfs_t files, clubd_status_sink sink) {
    evreplay_report report;
    return fill_print(files, sink, &report);
}

static const clubd_read_command fill_command = {"fill", "usage: clubd fill --dir D", "clubd fill", fill_of};

static int32_t say_names(int32_t count) {
    if (count == ALONE) return lakenames_program_plain(&club_application, clubd_names_folder);
    (void)fputs("usage: clubd names\n", stderr);
    return CLUBD_STATUS_USAGE;
}

int32_t clubd_words(int32_t count, char **words) {
    if (count > 1 && strcmp(words[1], NAMES) == 0) return say_names(count);
    if (count > 1 && strcmp(words[1], fill_command.word) == 0) return clubd_read(&fill_command, count, words);
    return clubd_dispatch(count, words);
}
