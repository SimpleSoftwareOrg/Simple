#include <dirent.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "tools/hwmeter/hwsys.h"

enum { HWSYS_PATH_MAX = 1408 };

static char hwsys_child_path[HWSYS_PATH_MAX];

static bool hwsys_is_child_dir(const char *parent, const struct dirent *entry) {
    struct stat about;
    int written;
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
        return false;
    }
    written = snprintf(hwsys_child_path, sizeof hwsys_child_path, "%s/%s", parent, entry->d_name);
    if (written < 0 || (size_t)written >= sizeof hwsys_child_path) {
        return false;
    }
    return stat(hwsys_child_path, &about) == 0 && S_ISDIR(about.st_mode);
}

static int64_t hwsys_walk_dir(DIR *folder, const char *path, bool (*take)(void *ctx, const char *name), void *take_ctx) {
    bool keep_going = true;
    while (keep_going) {
        const struct dirent *entry;
        errno = 0;
        entry = readdir(folder);
        if (entry == NULL) {
            return -(int64_t)errno;
        }
        if (hwsys_is_child_dir(path, entry)) {
            keep_going = take(take_ctx, entry->d_name);
        }
    }
    return 0;
}

int64_t hwsys_list_dirs(void *ctx, const char *path, bool (*take)(void *ctx, const char *name), void *take_ctx) {
    DIR *folder = opendir(path);
    int64_t result;
    (void)ctx;
    if (folder == NULL) {
        return -(int64_t)errno;
    }
    result = hwsys_walk_dir(folder, path, take, take_ctx);
    (void)closedir(folder);
    return result;
}
