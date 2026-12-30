#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/clubd_status.h"
#include "tools/fill/fill.h"

enum { DIRECTORY_MODE = 0700 };

static posix_fs_t event_directory;

static void print_line(void *context, clubd_line *line) {
    FILE *stream = line->error ? stderr : stdout;
    (void)context;
    line->lost = fwrite(line->text.ptr, 1, line->text.len, stream) != line->text.len || fputc('\n', stream) == EOF;
}

int main(int count, char **words) {
    static posix_fs_sys_t table;
    evreplay_report report;
    int32_t code;
    if (count != 3 || strcmp(words[1], "--dir") != 0 || words[2][0] == '\0') {
        (void)fputs("usage: fill --dir D\n", stderr);
        return FILL_USAGE;
    }
    table = clubd_status_table();
    if (posix_fs_open(&event_directory, &table, NULL, words[2], DIRECTORY_MODE) != PORTS_KFS_OK) {
        (void)fputs("fill: cannot open the data directory\n", stderr);
        return FILL_FAILED;
    }
    code = fill_print(posix_fs_port(&event_directory), (clubd_status_sink){NULL, print_line}, &report);
    posix_fs_close(&event_directory);
    return fflush(stdout) == 0 ? code : FILL_FAILED;
}
