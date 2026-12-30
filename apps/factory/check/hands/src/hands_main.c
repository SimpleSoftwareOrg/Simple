#include "apps/factory/check/hands/hands_io.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { HANDS_DIR_MODE = 0700, HANDS_LEAST_WORDS = 2 };

enum { HANDS_FOLDER_WORD = 2, HANDS_LIST_WORDS };

enum { HANDS_OLD_WORD = 2, HANDS_NEW_WORD, HANDS_COMPARE_WORDS };

static posix_fs_t hands_files;
static posix_fs_sys_t hands_calls;

static int32_t usage(void) {
    (void)fputs("usage: factory-hands list DIR\n"
                "       factory-hands compare OLD NEW\n"
                "list: 0 written, 1 cut, 2 could not, 3 wrong words\n"
                "compare: 0 same, 1 different, 2 cannot read, 3 wrong words\n",
                stderr);
    return HANDS_EXIT_USAGE;
}

static int64_t make_nothing(void *context, const char *path, unsigned mode) {
    (void)context;
    (void)path;
    (void)mode;
    return -ENOENT;
}

static bool open_folder(const char *path) {
    hands_calls = posix_fs_sys_libc;
    hands_calls.mkdir = make_nothing;
    return posix_fs_open(&hands_files, &hands_calls, NULL, (posix_fs_dir_t){path, HANDS_DIR_MODE}) == PORTS_KFS_OK;
}

static void say_collect_error(hands_collect_rc status) {
    if (status == HANDS_COLLECT_TOO_MANY) {
        (void)fputs("factory-hands: more than 4096 blocks\n", stderr);
    } else if (status == HANDS_COLLECT_FULL) {
        (void)fputs("factory-hands: out of static text room\n", stderr);
    } else if (status == HANDS_COLLECT_DAMAGED) {
        (void)fputs("factory-hands: events.raw is damaged\n", stderr);
    } else {
        (void)fputs("factory-hands: cannot read events.raw\n", stderr);
    }
}

static int32_t report_collect_status(const hands_work *work, hands_collect_rc status) {
    if (status == HANDS_COLLECT_CUT) {
        (void)fprintf(stderr, "factory-hands: events.raw is cut; %llu bytes were not read\n",
                      (unsigned long long)work->runner.unread_bytes);
        return HANDS_EXIT_DIFF;
    }
    if (status == HANDS_COLLECT_OK) return HANDS_EXIT_OK;
    say_collect_error(status);
    return HANDS_EXIT_ERROR;
}

static int32_t collect_set(hands_work *work, uint32_t set_index) {
    const char *set_name = NULL;
    if (!hands_programs_set(set_index, &work->programs, &set_name)) {
        (void)fputs("factory-hands: cannot build the program table\n", stderr);
        return HANDS_EXIT_ERROR;
    }
    const hands_collect_args args = {
        .list = &work->primary, .rows = work->programs.rows, .row_count = work->programs.row_count,
        .group_bytes = factory_host.group_bytes, .work_root = hands_work_root(), .set_name = set_name,
        .append = set_index > 0u, .runner = &work->runner, .filled = &work->filled,
        .files = posix_fs_port(&hands_files)};
    return report_collect_status(work, hands_collect(&args));
}

static int32_t collect_and_write(hands_work *work) {
    int32_t status = HANDS_EXIT_OK;
    for (uint32_t set_index = 0u; set_index < HANDS_SET_COUNT && status == HANDS_EXIT_OK; set_index++) {
        status = collect_set(work, set_index);
    }
    posix_fs_close(&hands_files);
    if (status != HANDS_EXIT_OK) return status;
    if (!hands_write_stream(&work->primary, stdout) || fflush(stdout) != 0 || ferror(stdout) != 0) {
        (void)fputs("factory-hands: cannot write list\n", stderr);
        return HANDS_EXIT_ERROR;
    }
    return HANDS_EXIT_OK;
}

static int32_t run_list(hands_work *work, const char *folder) {
    if (!open_folder(folder)) {
        (void)fputs("factory-hands: cannot open folder\n", stderr);
        return HANDS_EXIT_ERROR;
    }
    return collect_and_write(work);
}

static bool slurp_file(const char *path, char *buffer, size_t cap, size_t *used) {
    FILE *file = fopen(path, "rb");
    int32_t extra;
    bool read_ok;
    if (file == NULL) {
        (void)fprintf(stderr, "factory-hands: cannot open %s\n", path);
        return false;
    }
    *used = fread(buffer, 1u, cap, file);
    extra = fgetc(file);
    read_ok = ferror(file) == 0 && extra == EOF;
    (void)fclose(file);
    if (!read_ok) (void)fprintf(stderr, "factory-hands: cannot read %s or it is too large\n", path);
    return read_ok;
}

static bool read_file_list(const char *path, char *buffer, size_t cap, hands_list *list) {
    size_t used = 0u;
    if (!slurp_file(path, buffer, cap, &used)) return false;
    if (hands_read_list(buffer, used, list) != HANDS_READ_OK) {
        (void)fprintf(stderr, "factory-hands: invalid list in %s\n", path);
        return false;
    }
    return true;
}

static int32_t run_compare(hands_work *work, const char *old_path, const char *new_path) {
    uint32_t diffs;
    if (!read_file_list(old_path, work->file_buffer, HANDS_FILE_MAX, &work->primary)) return HANDS_EXIT_ERROR;
    if (!read_file_list(new_path, work->file_buffer, HANDS_FILE_MAX, &work->secondary)) return HANDS_EXIT_ERROR;
    if (work->primary.block_count == 0u || work->secondary.block_count == 0u) {
        (void)fputs("factory-hands: a list has no blocks to compare\n", stderr);
        return HANDS_EXIT_ERROR;
    }
    diffs = hands_compare(&work->primary, &work->secondary, &work->cmp, stdout);
    if (fflush(stdout) != 0 || ferror(stdout) != 0) {
        (void)fputs("factory-hands: cannot write comparison\n", stderr);
        return HANDS_EXIT_ERROR;
    }
    return diffs == 0u ? HANDS_EXIT_OK : HANDS_EXIT_DIFF;
}

int32_t hands_main(hands_work *work, int32_t count, char *const *words) {
    if (work == NULL || words == NULL || count < HANDS_LEAST_WORDS) return usage();
    if (strcmp(words[1], "list") == 0) {
        if (count != HANDS_LIST_WORDS) return usage();
        return run_list(work, words[HANDS_FOLDER_WORD]);
    }
    if (strcmp(words[1], "compare") == 0) {
        if (count != HANDS_COMPARE_WORDS) return usage();
        return run_compare(work, words[HANDS_OLD_WORD], words[HANDS_NEW_WORD]);
    }
    return usage();
}
