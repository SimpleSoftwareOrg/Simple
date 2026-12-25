#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/io/markpage/markpage.h"
#include "lib/io/markpage/src/markpage_internal.h"

enum { MARKPAGE_MODE = 0600 };

static bool make_size(int descriptor) {
    static const unsigned char zeros[MARKPAGE_BYTES];
    struct stat info;
    if (fstat(descriptor, &info) != 0) return false;
    if (info.st_size == MARKPAGE_BYTES) return true;
    return ftruncate(descriptor, 0) == 0 && pwrite(descriptor, zeros, sizeof zeros, 0) == MARKPAGE_BYTES;
}

static markpage map_page(int descriptor) {
    void *memory;
    errno = 0;
    memory = mmap(NULL, MARKPAGE_BYTES, PROT_READ | PROT_WRITE, MAP_SHARED, descriptor, 0);
    return errno == 0 ? (markpage){.bytes = memory, .mapped = true} : (markpage){.bytes = NULL};
}

bool markpage_open(markpage *page, const char *path) {
    int descriptor = open(path, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, MARKPAGE_MODE);
    *page = (markpage){.bytes = NULL};
    if (descriptor < 0) return false;
    if (make_size(descriptor)) *page = map_page(descriptor);
    (void)close(descriptor);
    if (page->mapped) markpage_begin(page);
    return page->mapped;
}

void markpage_close(markpage *page) {
    if (page->mapped) (void)munmap(page->bytes, MARKPAGE_BYTES);
    *page = (markpage){.bytes = NULL};
}
