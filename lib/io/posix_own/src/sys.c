#define _GNU_SOURCE
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>

#include "lib/io/posix_own/src/own_internal.h"

enum { LINKS_OF_ONE_THREAD = 3 };

static ucontext_t registers;

bool pown_sys_registers(void) {
    return getcontext(&registers) == 0;
}

bool pown_sys_alone(void) {
    struct stat threads;
    return stat("/proc/self/task", &threads) == 0 && threads.st_nlink == LINKS_OF_ONE_THREAD;
}

bool pown_sys_maps(char *text, size_t room, size_t *length) {
    const int32_t file = open("/proc/self/maps", O_RDONLY | O_CLOEXEC);
    ssize_t count = 1;
    *length = 0;
    if (file < 0) return false;
    while (count > 0 && *length < room) {
        count = read(file, text + *length, room - *length);
        if (count > 0) *length += (size_t)count;
    }
    (void)close(file);
    return count == 0;
}

bool pown_sys_unmark(void) {
    static const char SINCE_NOW[] = "4";
    const int32_t file = open("/proc/self/clear_refs", O_WRONLY | O_CLOEXEC);
    bool written;
    if (file < 0) return false;
    written = write(file, SINCE_NOW, sizeof SINCE_NOW - 1u) == (ssize_t)(sizeof SINCE_NOW - 1u);
    (void)close(file);
    return written;
}

bool pown_sys_open(pown_reader *reader) {
    reader->memory = open("/proc/self/mem", O_RDONLY | O_CLOEXEC);
    reader->marks = open("/proc/self/pagemap", O_RDONLY | O_CLOEXEC);
    if (reader->memory >= 0 && reader->marks >= 0) return sysconf(_SC_PAGESIZE) == POWN_PAGE;
    return false;
}

void pown_sys_close(const pown_reader *reader) {
    if (reader->memory >= 0) (void)close(reader->memory);
    if (reader->marks >= 0) (void)close(reader->marks);
}

bool pown_sys_read(int32_t file, uint64_t offset, void *into, size_t size) {
    return pread(file, into, size, (off_t)offset) == (ssize_t)size;
}

bool pown_give_back(void *pages, size_t size) {
    if (pages == NULL || pown_address(pages) % POWN_PAGE != 0 || size % POWN_PAGE != 0) return false;
    return madvise(pages, size, MADV_DONTNEED) == 0;
}
