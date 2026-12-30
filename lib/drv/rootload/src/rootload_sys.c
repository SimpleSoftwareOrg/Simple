#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#include "lib/drv/rootload/src/rootload_internal.h"

enum { OTHERS_WRITE = S_IWGRP | S_IWOTH };

bool rootload_is_held(const struct stat *found, const rootload_reader *reader) {
    if (!S_ISDIR(found->st_mode) && !S_ISREG(found->st_mode)) return false;
    if ((found->st_mode & OTHERS_WRITE) != 0) return false;
    return found->st_uid != reader->user || reader->own_allowed;
}

int32_t rootload_folder(const char *path) {
    return path == NULL ? -1 : open(path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
}

bool rootload_held(int32_t file, bool own_allowed) {
    rootload_reader reader = {.user = geteuid(), .own_allowed = own_allowed};
    struct stat found;
    return fstat(file, &found) == 0 && rootload_is_held(&found, &reader);
}

bool rootload_text(int32_t file, char *text, size_t *length) {
    *length = 0;
    while (*length < ROOTORDER_TEXT_BYTES) {
        ssize_t taken = read(file, text + *length, ROOTORDER_TEXT_BYTES - *length);
        if (taken < 0 && errno == EINTR) continue;
        if (taken < 0) return false;
        if (taken == 0) return true;
        *length += (size_t)taken;
    }
    return false;
}

void rootload_shut(int32_t file) {
    if (file >= 0) (void)close(file);
}
