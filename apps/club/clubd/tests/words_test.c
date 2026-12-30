#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_status.h"
#include "apps/club/clubd/clubd_words.h"
#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"
#include "tools/fill/fill.h"
#include "tools/lake/names/lakenames_program.h"

enum { NAMES_MAX = 32, FILE_ROOM = 8388608, WORDS_MAX = 5, WORD_BYTES = 64 };

typedef struct folder {
    ports_kfs_dirent_t names[NAMES_MAX];
    unsigned char events[FILE_ROOM];
    size_t events_bytes;
    uint32_t count;
} folder;

static folder before;
static folder after;
static uint32_t said_lines;
static uint32_t said_errors;

static bool count_line(void *context, bool error, core_str_t text) {
    (void)context;
    (void)text;
    said_lines++;
    said_errors += error ? 1u : 0u;
    return true;
}

static bool look(folder *seen) {
    ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA);
    bool more = false;
    memset(seen, 0, sizeof *seen);
    if (files.ops->list(files.ctx, core_str_from_cstr(""), seen->names, NAMES_MAX, &seen->count, &more) != PORTS_KFS_OK) return false;
    if (more || seen->count == 0) return false;
    return files.ops->read_all(files.ctx, core_str_from_cstr("events.raw"), seen->events, FILE_ROOM, &seen->events_bytes) == PORTS_KFS_OK;
}

static bool count_names(void *context, const char *text, size_t length) {
    uint32_t *lines = context;
    for (size_t place = 0; place < length; place++) *lines += text[place] == '\n' ? 1u : 0u;
    return length > 0;
}

static int32_t run(const char *first, const char *second, const char *third, const char *fourth) {
    static char room[WORDS_MAX][WORD_BYTES];
    static char *given[WORDS_MAX];
    const char *wanted[WORDS_MAX] = {"clubd", first, second, third, fourth};
    int32_t count = 0;
    while (count < WORDS_MAX && wanted[count] != NULL) {
        snprintf(room[count], sizeof room[count], "%s", wanted[count]);
        given[count] = room[count];
        count++;
    }
    return clubd_words(count, given);
}

static void t_fill_leaves_a_folder_it_could_write_as_it_was(ctest_t *test) {
    evreplay_report report;
    CHECK(test, clubd_kit_serving() && kit_declared() && clubd_kit_stopped());
    CHECK(test, look(&before));
    CHECK(test, before.events_bytes > 0);
    said_lines = 0;
    said_errors = 0;
    CHECK_EQ_I64(test, fill_print(hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA), (clubd_status_sink){NULL, count_line}, &report), FILL_OK);
    CHECK_EQ_U64(test, said_errors, 0);
    CHECK(test, said_lines > 1);
    CHECK(test, look(&after));
    CHECK(test, memcmp(&before, &after, sizeof before) == 0);
}

static void t_odd_fill_command_lines_are_usage(ctest_t *test) {
    CHECK_EQ_I64(test, run("fill", NULL, NULL, NULL), CLUBD_STATUS_USAGE);
    CHECK_EQ_I64(test, run("fill", "--dir", "", NULL), CLUBD_STATUS_USAGE);
    CHECK_EQ_I64(test, run("fill", "--port", "/srv/clubd", NULL), CLUBD_STATUS_USAGE);
    CHECK_EQ_I64(test, run("fill", "--dir", "/srv/clubd", "extra"), CLUBD_STATUS_USAGE);
    CHECK_EQ_I64(test, run("fil", "--dir", "/srv/clubd", NULL), CLUBD_STATUS_USAGE);
}

static void t_a_missing_folder_is_a_failure(ctest_t *test) {
    CHECK_EQ_I64(test, run("fill", "--dir", "/proc/clubd-fill-missing", NULL), CLUBD_STATUS_FAILED);
}

static void t_names_has_a_folder_for_every_catalog_and_takes_no_more_words(ctest_t *test) {
    uint32_t lines = 0;
    CHECK_EQ_I64(test, lakenames_print_plain(&club_application, clubd_names_folder, count_names, &lines), LAKENAMES_OK);
    CHECK(test, lines > club_application.system_count);
    CHECK_EQ_I64(test, run("names", "--dir", "/srv/clubd", NULL), CLUBD_STATUS_USAGE);
}

static void t_the_other_words_go_on_to_the_dispatch(ctest_t *test) {
    CHECK_EQ_I64(test, run("status", "--dir", "", NULL), CLUBD_STATUS_USAGE);
    CHECK_EQ_I64(test, run("states", "--dir", "/proc/clubd-fill-missing", NULL), CLUBD_STATUS_FAILED);
}

CTEST_SUITE("clubd_words", {"fill_leaves_a_folder_it_could_write_as_it_was", t_fill_leaves_a_folder_it_could_write_as_it_was},
            {"odd_fill_command_lines_are_usage", t_odd_fill_command_lines_are_usage},
            {"a_missing_folder_is_a_failure", t_a_missing_folder_is_a_failure},
            {"names_has_a_folder_for_every_catalog_and_takes_no_more_words", t_names_has_a_folder_for_every_catalog_and_takes_no_more_words},
            {"the_other_words_go_on_to_the_dispatch", t_the_other_words_go_on_to_the_dispatch})
