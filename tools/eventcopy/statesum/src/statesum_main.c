#include <stdio.h>

#include "apps/factory/app/factory_app.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "tools/eventcopy/statesum/statesum.h"

enum { STATESUM_FAILED = 1, STATESUM_USAGE = 2, STATESUM_MODE = 0700 };

static statesum main_sum;
static posix_fs_t main_folder;

static int refuse(int code, const char *reason) {
    (void)fprintf(stderr, "statesum: %s\n", reason);
    return code;
}

static int finish(void) {
    char room[STATESUM_LINE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, room, sizeof room) || !statesum_say(&main_sum, &line)) return refuse(STATESUM_FAILED, "no line");
    if (puts(core_buf_cstr(&line)) == EOF || fflush(stdout) != 0) return refuse(STATESUM_FAILED, "the line cannot be written");
    return 0;
}

int main(int count, char **words) {
    bool good;
    if (count != 2) return refuse(STATESUM_USAGE, "usage: statesum FOLDER");
    if (posix_fs_open(&main_folder, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){words[1], STATESUM_MODE}) != PORTS_KFS_OK) {
        return refuse(STATESUM_USAGE, "the folder cannot be opened");
    }
    good = statesum_run(&main_sum, &factory_host, posix_fs_port(&main_folder));
    posix_fs_close(&main_folder);
    if (good) return finish();
    (void)fprintf(stderr, "statesum: the event file does not open: result %d, offset %llu\n", (int)main_sum.report.result,
                  (unsigned long long)main_sum.report.offset);
    return STATESUM_FAILED;
}
