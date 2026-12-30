#include "apps/club/clubd/clubd_words.h"

#include <string.h>

#include "apps/club/clubd/clubd_status.h"
#include "tools/fill/fill.h"

static int32_t fill_of(ports_kfs_t files, clubd_status_sink sink) {
    evreplay_report report;
    return fill_print(files, sink, &report);
}

static const clubd_read_command fill_command = {"fill", "usage: clubd fill --dir D", "clubd fill", fill_of};

int32_t clubd_words(int32_t count, char **words) {
    if (count > 1 && strcmp(words[1], fill_command.word) == 0) return clubd_read(&fill_command, count, words);
    return clubd_dispatch(count, words);
}
