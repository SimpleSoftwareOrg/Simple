#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "apps/factory/check/check.h"
#include "lib/base/core/parse.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { MAIN_FOLDER_WORD = 2, MAIN_WORDS = 3, MAIN_MOST_WORDS = 4, MAIN_DIR_MODE = 0700 };

static check_report main_report;
static posix_fs_t main_files;
static posix_fs_t main_blobs;
static char main_path[CHECK_PATH];
static posix_fs_sys_t main_calls;

static int32_t usage(void) {
    (void)fputs("usage: factory-check replay DIR [LEAST-STEPS]\n"
                "DIR holds events.raw and blobs; nothing in it is changed\n"
                "0: same, 1: different, 2: not proven, 3: wrong words\n",
                stderr);
    return CHECK_USAGE;
}

static int64_t make_nothing(void *context, const char *path, unsigned mode) {
    (void)context;
    (void)path;
    (void)mode;
    return -ENOENT;
}

static bool open_folder(posix_fs_t *files, const char *path) {
    main_calls = posix_fs_sys_libc;
    main_calls.mkdir = make_nothing;
    return posix_fs_open(files, &main_calls, NULL, (posix_fs_dir_t){path, MAIN_DIR_MODE}) == PORTS_KFS_OK;
}

static bool open_both(const char *folder) {
    const int32_t bytes = snprintf(main_path, sizeof main_path, "%s/blobs", folder);
    if (bytes < 0 || (size_t)bytes >= sizeof main_path) return false;
    return open_folder(&main_files, folder) && open_folder(&main_blobs, main_path);
}

static check_verdict check_folder(check_work *work, check_input *input, const char *folder) {
    check_verdict verdict = CHECK_NOT_PROVEN;
    if (open_both(folder)) {
        input->files = posix_fs_port(&main_files);
        input->blobs = posix_fs_port(&main_blobs);
        verdict = check_replay(work, input, &main_report);
        check_say(stdout, &main_report, input->host->application);
    } else {
        (void)fputs("factory-check: there is no such folder with a folder blobs in it\n", stderr);
    }
    posix_fs_close(&main_blobs);
    posix_fs_close(&main_files);
    return verdict;
}

int32_t check_main(check_work *work, const evhost_config *host, int32_t count, char *const *words) {
    check_input input = {.host = host, .least_steps = CHECK_LEAST_STEPS};
    if (count < MAIN_WORDS || count > MAIN_MOST_WORDS || strcmp(words[1], "replay") != 0) return usage();
    if (count == MAIN_MOST_WORDS && !core_parse_u64(core_str_from_cstr(words[MAIN_WORDS]), &input.least_steps)) return usage();
    return (int32_t)check_folder(work, &input, words[MAIN_FOLDER_WORD]);
}
