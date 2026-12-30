#define _GNU_SOURCE
#include <fcntl.h>
#include <stddef.h>

#include "lib/io/posix_dl/posix_dl.h"

static bool is_plain_name(const char *name) {
    if (name == NULL || name[0] == '\0') return false;
    size_t length = 0;
    while (name[length] != '\0' && name[length] != '/') length++;
    return name[length] == '\0';
}

static bool ends_in_a_name(const char *path) {
    size_t end = 0;
    size_t start = 0;
    for (; path[end] != '\0'; end++) {
        if (path[end] == '/') start = end + 1u;
    }
    if (end == 1u && start == 1u) return true;
    if (start == end) return false;
    return path[start] != '.' || (end - start > 1u && path[start + 1u] != '.') || end - start > 2u;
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
