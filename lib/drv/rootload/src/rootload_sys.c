#include <errno.h>
#include <unistd.h>

#include "lib/drv/rootload/src/rootload_internal.h"

uint32_t rootload_user(void) {
    return geteuid();
}

bool rootload_is_held(const struct stat *found, const rootload_reader *reader) {
    if (!S_ISDIR(found->st_mode) && !S_ISREG(found->st_mode)) return false;
    if ((found->st_mode & ROOTLOAD_OTHERS_WRITE) != 0) return false;
    return found->st_uid != reader->user || reader->own_allowed;
}

bool rootload_held(int32_t file, bool own_allowed) {
    rootload_reader reader = {.user = rootload_user(), .own_allowed = own_allowed};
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
