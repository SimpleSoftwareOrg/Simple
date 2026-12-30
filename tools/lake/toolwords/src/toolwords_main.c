#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/lake/toolwords/toolwords.h"

enum {
    TOOLWORDS_PATH_BYTES = 4096,
    TOOLWORDS_DIRECTORY_MODE = 0700,
    TOOLWORDS_DECIMAL = 10
};

static _Alignas(8) unsigned char toolwords_memory[TOOLWORDS_MEMORY_BYTES];
static char toolwords_directory[TOOLWORDS_PATH_BYTES];
static toolwords toolwords_state;
static posix_fs_sys_t toolwords_reading;
static posix_fs_t toolwords_files;

static int64_t refuse_mkdir(void *context, const char *path, unsigned mode) {
    (void)context;
    (void)path;
    (void)mode;
    return -EROFS;
}

static int64_t open_for_reading(void *context, int directory, const char *name, posix_fs_open_kind_t kind) {
    if (kind != POSIX_FS_OPEN_READ) return -EROFS;
    return posix_fs_sys_libc.openat(context, directory, name, kind);
}

static int64_t refuse_rename(void *context, int directory, const char *from, const char *target) {
    (void)context;
    (void)directory;
    (void)from;
    (void)target;
    return -EROFS;
}

static int64_t refuse_unlink(void *context, int directory, const char *name) {
    (void)context;
    (void)directory;
    (void)name;
    return -EROFS;
}

static bool write_out(void *context, const char *text, size_t length) {
    (void)context;
    return fwrite(text, 1, length, stdout) == length;
}

static bool parse_u16(const char *text, uint16_t *value) {
    uint64_t number = 0;
    size_t index;
    if (text == NULL || text[0] == '\0') return false;
    for (index = 0; text[index] != '\0'; index++) {
        if (text[index] < '0' || text[index] > '9') return false;
        number = number * TOOLWORDS_DECIMAL + (uint64_t)(text[index] - '0');
        if (number > UINT16_MAX) return false;
    }
    if (number == 0) return false;
    *value = (uint16_t)(number & UINT16_MAX);
    return true;
}

static bool split_path(const char *path, core_str_t *name) {
    const char *slash = strrchr(path, '/');
    size_t directory_bytes = slash == NULL ? 0 : (size_t)(slash - path);
    if (directory_bytes >= sizeof toolwords_directory) return false;
    if (slash == NULL) memcpy(toolwords_directory, ".", 2);
    if (slash == path) memcpy(toolwords_directory, "/", 2);
    if (directory_bytes > 0) memcpy(toolwords_directory, path, directory_bytes);
    if (directory_bytes > 0) toolwords_directory[directory_bytes] = '\0';
    *name = core_str_from_cstr(slash == NULL ? path : slash + 1);
    return name->len > 0;
}

static bool open_directory(const char *path, core_str_t *name) {
    if (!split_path(path, name)) return false;
    toolwords_reading = posix_fs_sys_libc;
    toolwords_reading.mkdir = refuse_mkdir;
    toolwords_reading.openat = open_for_reading;
    toolwords_reading.renameat = refuse_rename;
    toolwords_reading.unlinkat = refuse_unlink;
    return posix_fs_open(&toolwords_files, &toolwords_reading, NULL, (posix_fs_dir_t){toolwords_directory, TOOLWORDS_DIRECTORY_MODE}) ==
           PORTS_KFS_OK;
}

static void say_part(bool *started, uint64_t count, const char *label) {
    if (count == 0) return;
    (void)fputs(*started ? ", " : "toolwords-rows: left out: ", stderr);
    (void)fprintf(stderr, "%llu %s", (unsigned long long)count, label);
    *started = true;
}

static void say_left_out(const toolwords_counts *counts) {
    bool started = false;
    say_part(&started, counts->without_time, "calls without a time");
    say_part(&started, counts->lone_answers, "answers without a call");
    say_part(&started, counts->torn_bytes, "bytes of a torn end");
    if (started) (void)fputc('\n', stderr);
}

static int exit_of(toolwords_rc result) {
    static const char *const reasons[] = {
        "",
        "usage: toolwords-rows SYSTEM CALLED ANSWERED FILE",
        "no file of that name",
        "the file cannot be read",
        "the file is damaged, or the numbers are not those of called and answered",
        "the rows cannot be written",
        "more than 4096 calls without an answer",
    };
    static const int codes[] = {
        TOOLWORDS_OK, TOOLWORDS_USAGE, TOOLWORDS_MISSING, TOOLWORDS_READ,
        TOOLWORDS_FOREIGN, TOOLWORDS_OUTPUT, TOOLWORDS_TOO_MANY,
    };
    if (result != TOOLWORDS_OK) (void)fprintf(stderr, "toolwords-rows: %s\n", reasons[result]);
    return codes[result];
}

static toolwords_rc read_file(const toolwords_args *numbers, core_str_t name) {
    toolwords_args args = *numbers;
    toolwords_rc result;
    args.files = posix_fs_port(&toolwords_files);
    args.name = name;
    args.write = write_out;
    args.memory = toolwords_memory;
    args.memory_bytes = sizeof toolwords_memory;
    result = toolwords_run(&toolwords_state, &args);
    posix_fs_close(&toolwords_files);
    if (fflush(stdout) != 0 && result == TOOLWORDS_OK) return TOOLWORDS_OUTPUT;
    if (result == TOOLWORDS_OK) say_left_out(&toolwords_state.counts);
    return result;
}

int main(int count, char **arguments) {
    toolwords_args numbers;
    core_str_t name;
    memset(&numbers, 0, sizeof numbers);
    if (count != 5 || !parse_u16(arguments[1], &numbers.system) || !parse_u16(arguments[2], &numbers.called_kind) ||
        !parse_u16(arguments[3], &numbers.answered_kind) || numbers.called_kind == numbers.answered_kind) {
        return exit_of(TOOLWORDS_USAGE);
    }
    if (!open_directory(arguments[4], &name)) return exit_of(TOOLWORDS_READ);
    return exit_of(read_file(&numbers, name));
}
