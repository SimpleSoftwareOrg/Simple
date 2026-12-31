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
#include "tools/evnames/evnames_program.h"

enum { NAMES_MAX = 32, FILE_ROOM = 8388608, WORDS_MAX = 5, WORD_BYTES = 64, SERVE_WORDS = 8, PLAIN_WORDS = 6 };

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

static void count_line(void *context, clubd_line *line) {
    (void)context;
    said_lines++;
    said_errors += line->error ? 1u : 0u;
}

static const clubd_status_sink_ops count_sink_ops = {count_line};

static bool look(folder *seen) {
    ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA);
    bool more = false;
    memset(seen, 0, sizeof *seen);
    if (files.ops->list(files.ctx, core_str_from_cstr(""), (ports_kfs_page_t){seen->names, NAMES_MAX, &seen->count, &more}) != PORTS_KFS_OK) return false;
    if (more || seen->count == 0) return false;
    return files.ops->read_all(files.ctx, core_str_from_cstr("events.raw"), (ports_room_t){seen->events, FILE_ROOM}, &seen->events_bytes) == PORTS_KFS_OK;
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
    CHECK_EQ_I64(test, fill_print(hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA), (clubd_status_sink){NULL, &count_sink_ops}, &report), FILL_OK);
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
    CHECK_EQ_I64(test, evnames_print_plain(&club_application, clubd_names_folder, count_names, &lines), EVNAMES_OK);
    CHECK(test, lines > club_application.system_count);
    CHECK_EQ_I64(test, run("names", "--dir", "/srv/clubd", NULL), CLUBD_STATUS_USAGE);
}

static void t_the_other_words_go_on_to_the_dispatch(ctest_t *test) {
    CHECK_EQ_I64(test, run("status", "--dir", "", NULL), CLUBD_STATUS_USAGE);
    CHECK_EQ_I64(test, run("states", "--dir", "/proc/clubd-fill-missing", NULL), CLUBD_STATUS_FAILED);
}

static bool same_words(char *const *words, const char *const *wanted, int32_t count) {
    for (int32_t index = 0; index < count; index++) {
        if (strcmp(words[index], wanted[index]) != 0) return false;
    }
    return true;
}

static void t_serve_leaves_out_the_folder_of_the_application(ctest_t *test) {
    static char serve[] = "serve";
    static char program[] = "clubd";
    static char folder_word[] = "--app-dir";
    static char folder_value[] = "/srv/application";
    static char data_word[] = "--dir";
    static char data_value[] = "/srv/clubd";
    static char port_word[] = "--port";
    static char port_value[] = "8080";
    static const char *const wanted[] = {"clubd", "serve", "--dir", "/srv/clubd", "--port", "8080"};
    char *first[] = {program, serve, folder_word, folder_value, data_word, data_value, port_word, port_value};
    char *middle[] = {program, serve, data_word, data_value, folder_word, folder_value, port_word, port_value};
    char *last[] = {program, serve, data_word, data_value, port_word, port_value, folder_word, folder_value};
    CHECK_EQ_I64(test, clubd_words_without_folder(SERVE_WORDS, first), PLAIN_WORDS);
    CHECK_EQ_I64(test, clubd_words_without_folder(SERVE_WORDS, middle), PLAIN_WORDS);
    CHECK_EQ_I64(test, clubd_words_without_folder(SERVE_WORDS, last), PLAIN_WORDS);
    CHECK(test, same_words(first, wanted, PLAIN_WORDS) && same_words(middle, wanted, PLAIN_WORDS) && same_words(last, wanted, PLAIN_WORDS));
    CHECK_EQ_I64(test, clubd_words_without_folder(PLAIN_WORDS, last), PLAIN_WORDS);
}

static void t_a_folder_that_is_no_option_stays_and_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, run("serve", "--app-dir", NULL, NULL), CLUBD_STATUS_USAGE);
    CHECK_EQ_I64(test, run("serve", "--app-dir", "", NULL), CLUBD_STATUS_USAGE);
    CHECK_EQ_I64(test, run("status", "--app-dir", "/srv/application", NULL), CLUBD_STATUS_USAGE);
}

CTEST_SUITE("clubd_words", {"fill_leaves_a_folder_it_could_write_as_it_was", t_fill_leaves_a_folder_it_could_write_as_it_was},
            {"odd_fill_command_lines_are_usage", t_odd_fill_command_lines_are_usage},
            {"a_missing_folder_is_a_failure", t_a_missing_folder_is_a_failure},
            {"names_has_a_folder_for_every_catalog_and_takes_no_more_words", t_names_has_a_folder_for_every_catalog_and_takes_no_more_words},
            {"the_other_words_go_on_to_the_dispatch", t_the_other_words_go_on_to_the_dispatch},
            {"serve_leaves_out_the_folder_of_the_application", t_serve_leaves_out_the_folder_of_the_application},
            {"a_folder_that_is_no_option_stays_and_is_refused", t_a_folder_that_is_no_option_stays_and_is_refused})
