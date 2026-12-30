#define _GNU_SOURCE
#include <fcntl.h>
#include <stddef.h>
#include <string.h>

#include "lib/io/posix_dl/posix_dl.h"

static bool is_plain_name(const char *name) {
    if (name == NULL || name[0] == '\0') return false;
    size_t length = 0;
    while (name[length] != '\0' && name[length] != '/') length++;
    return name[length] == '\0';
}

static const char *last_part(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash == NULL ? path : slash + 1;
}

static bool ends_in_a_name(const char *path) {
    const char *last = last_part(path);
    if (last[0] == '\0') return strcmp(path, "/") == 0;
    return strcmp(last, ".") != 0 && strcmp(last, "..") != 0;
}

int32_t pdl_folder(const char *path) {
    return path == NULL || !ends_in_a_name(path) ? -1 : open(path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
}

int32_t pdl_step(int32_t folder, const char *name) {
    if (folder < 0 || !is_plain_name(name) || name[0] == '.') return -1;
    return openat(folder, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
}

int32_t pdl_source(int32_t folder, const char *name) {
    if (folder < 0 || !is_plain_name(name)) return -1;
    return openat(folder, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);
}
