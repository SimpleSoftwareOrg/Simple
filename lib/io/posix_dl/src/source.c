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

int32_t pdl_folder(const char *path) {
    return path == NULL ? -1 : open(path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
}

int32_t pdl_step(int32_t folder, const char *name) {
    if (folder < 0 || !is_plain_name(name) || name[0] == '.') return -1;
    return openat(folder, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
}

int32_t pdl_source(int32_t folder, const char *name) {
    if (folder < 0 || !is_plain_name(name)) return -1;
    return openat(folder, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);
}
