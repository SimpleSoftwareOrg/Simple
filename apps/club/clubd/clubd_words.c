#include "apps/club/clubd/clubd_words.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_status.h"
#include "tools/fill/fill.h"
#include "tools/evnames/evnames_program.h"

enum { ALONE = 2, OPTIONS_AT = 2, OPTION_WORDS = 2 };

static const char NAMES[] = "names";

const char clubd_names_folder[] = "apps/club/app";

static int32_t fill_of(ports_kfs_t files, clubd_status_sink sink) {
    evreplay_report report;
    return fill_print(files, sink, &report);
}

static const clubd_read_command fill_command = {"fill", "usage: clubd fill --dir D", "clubd fill", fill_of};

static int32_t say_names(int32_t count) {
    if (count == ALONE) return evnames_program_plain(&club_application, clubd_names_folder);
    (void)fputs("usage: clubd names\n", stderr);
    return CLUBD_STATUS_USAGE;
}

int32_t clubd_words_without_folder(int32_t count, char **words) {
    if (count <= OPTIONS_AT || strcmp(words[1], "serve") != 0) return count;
    for (int32_t index = OPTIONS_AT; index + 1 < count; index += OPTION_WORDS) {
        if (strcmp(words[index], "--app-dir") != 0 || words[index + 1][0] == '\0') continue;
        for (int32_t next = index + OPTION_WORDS; next < count; next++) words[next - OPTION_WORDS] = words[next];
        return count - OPTION_WORDS;
    }
    return count;
}

int32_t clubd_words(int32_t count, char **words) {
    if (count > 1 && strcmp(words[1], NAMES) == 0) return say_names(count);
    if (count > 1 && strcmp(words[1], fill_command.word) == 0) return clubd_read(&fill_command, count, words);
    return clubd_dispatch(clubd_words_without_folder(count, words), words);
}
