#include <dirent.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "apps/factory/loop/clean/looptree.h"
#include "apps/factory/loop/read/looptext.h"

extern ssize_t readlink(const char *path, char *into, size_t capacity);

enum { LOOPTREE_PROC_PATH = 320, LOOPTREE_WINDOW = 8192 };

typedef struct looptree_seen {
    char target[LOOPTREE_PATH_BYTES + 1];
    char window[LOOPTREE_WINDOW];
    char needle[LOOPTREE_PATH_BYTES + 1];
    core_str_t folder;
} looptree_seen;

static looptree_seen looptree_scan;

static bool looptree_link(const char *path) {
    const ssize_t length = readlink(path, looptree_scan.target, sizeof looptree_scan.target - 1u);
    core_str_t target;
    if (length <= 0) return false;
    looptree_scan.target[length] = '/';
    target = (core_str_t){looptree_scan.target, (size_t)length + 1u};
    return core_str_starts_with(target, looptree_scan.folder);
}

static bool looptree_links(const char *process) {
    static const char *const names[] = {"cwd", "root", "exe"};
    char path[LOOPTREE_PROC_PATH];
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        (void)snprintf(path, sizeof path, "/proc/%.16s/%s", process, names[index]);
        if (looptree_link(path)) return true;
    }
    return false;
}

static bool looptree_files(const char *process, bool *readable) {
    char path[LOOPTREE_PROC_PATH];
    const struct dirent *entry;
    DIR *files;
    bool found = false;
    (void)snprintf(path, sizeof path, "/proc/%.16s/fd", process);
    files = opendir(path);
    *readable = files != NULL;
    if (files == NULL) return false;
    entry = readdir(files);
    while (entry != NULL && !found) {
        (void)snprintf(path, sizeof path, "/proc/%.16s/fd/%.255s", process, entry->d_name);
        found = looptree_link(path);
        entry = readdir(files);
    }
    (void)closedir(files);
    return found;
}

static bool looptree_in_window(int32_t file) {
    char *window = looptree_scan.window;
    const size_t keep = looptree_scan.folder.len;
    size_t used = 0;
    ssize_t length = read(file, window, sizeof looptree_scan.window);
    while (length > 0) {
        used += (size_t)length;
        if (core_str_find((core_str_t){window, used}, looptree_scan.folder) != CORE_NPOS) return true;
        if (used > keep) {
            memmove(window, window + used - keep, keep);
            used = keep;
        }
        length = read(file, window + used, sizeof looptree_scan.window - used);
    }
    return false;
}

static bool looptree_maps(const char *process) {
    char path[LOOPTREE_PROC_PATH];
    int32_t file;
    bool found;
    (void)snprintf(path, sizeof path, "/proc/%.16s/maps", process);
    file = open(path, O_RDONLY | __O_CLOEXEC);
    if (file < 0) return false;
    found = looptree_in_window(file);
    (void)close(file);
    return found;
}

static bool looptree_used_by(const char *process) {
    bool readable;
    if (!looptext_between(process[0], '0', '9')) return false;
    if (looptree_files(process, &readable)) return true;
    return readable && (looptree_links(process) || looptree_maps(process));
}

bool looptree_opened(core_str_t folder) {
    const struct dirent *entry;
    core_buf_t needle;
    DIR *processes;
    bool found = false;
    (void)core_buf_init(&needle, looptree_scan.needle, sizeof looptree_scan.needle);
    core_buf_put_str(&needle, folder);
    core_buf_put_char(&needle, '/');
    looptree_scan.folder = core_buf_str(&needle);
    processes = opendir("/proc");
    if (processes == NULL || core_buf_overflow(&needle)) return true;
    entry = readdir(processes);
    while (entry != NULL && !found) {
        found = looptree_used_by(entry->d_name);
        entry = readdir(processes);
    }
    (void)closedir(processes);
    return found;
}
