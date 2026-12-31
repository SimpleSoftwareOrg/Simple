#include <errno.h>
#include <poll.h>
#include <unistd.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/rootload/src/rootload_internal.h"

void rootload_sleep(uint32_t milliseconds) {
    if (poll(NULL, 0, core_clamp_i32(milliseconds)) != 0) errno = 0;
}

uint32_t rootload_user(void) {
    return geteuid();
}

bool rootload_is_held(const struct stat *found, const rootload_reader *reader) {
    if (!S_ISDIR(found->st_mode) && !S_ISREG(found->st_mode)) return false;
    if ((found->st_mode & ROOTLOAD_OTHERS_WRITE) != 0) return false;
    if (reader->own_allowed || found->st_uid == 0) return true;
    return reader->user != 0 && found->st_uid != reader->user && found->st_uid == reader->owner;
}

bool rootload_held(int32_t file, int32_t folder, bool own_allowed) {
    rootload_reader reader = {.user = rootload_user(), .own_allowed = own_allowed};
    struct stat found;
    if (fstat(folder, &found) != 0) return false;
    reader.owner = found.st_uid;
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

bool rootload_is_missing(void) {
    return errno == ENOENT;
}

void rootload_shut(int32_t file) {
    if (file >= 0) (void)close(file);
}
