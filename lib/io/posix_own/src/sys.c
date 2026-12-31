#define _GNU_SOURCE
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>

#include "lib/io/posix_own/src/own_internal.h"

enum { LINKS_OF_ONE_THREAD = 3, WIPE_MARGIN = 128, WIPE_NEAR = 48, WIPED_WORDS = POWN_WIPED_BYTES / 8 };

typedef struct own_files {
    int32_t memory;
    int32_t marks;
    int32_t unmark;
    pid_t program;
} own_files;

static ucontext_t registers;
static ucontext_t wiper;
static own_files files;

bool pown_sys_registers(void) {
    return getcontext(&registers) == 0;
}

static void wipe_bytes(void *bytes, size_t size) {
    volatile unsigned char *cursor = bytes;
    for (size_t index = 0; index < size; index++) cursor[index] = 0;
}

__attribute__((noinline)) static size_t wipe_far(void) {
    volatile uintptr_t *words = NULL;
    uintptr_t lowest = 0;
    size_t untouched = 0;
    if (getcontext(&wiper) != 0) return POWN_WIPED_BYTES;
    lowest = (uintptr_t)wiper.uc_mcontext.gregs[REG_RSP] - WIPE_MARGIN - POWN_WIPED_BYTES;
    memcpy(&words, &lowest, sizeof lowest);
    while (untouched < WIPED_WORDS && words[untouched] == 0) untouched++;
    for (size_t index = untouched; index < WIPED_WORDS; index++) words[index] = 0;
    wipe_bytes(&wiper, sizeof wiper);
    return (WIPED_WORDS - untouched) * sizeof *words;
}

__attribute__((noinline)) static void wipe_near(void) {
    volatile uintptr_t words[WIPE_NEAR];
    for (size_t index = 0; index < WIPE_NEAR; index++) words[index] = 0;
}

size_t pown_wipe(void) {
    const size_t depth = wipe_far();
    wipe_near();
    return depth;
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
    return pown_opened() && files.unmark >= 0 && write(files.unmark, SINCE_NOW, sizeof SINCE_NOW - 1u) == (ssize_t)(sizeof SINCE_NOW - 1u);
}

static void close_one(int32_t file) {
    if (file >= 0) (void)close(file);
}

bool pown_opened(void) {
    return files.program != 0 && files.program == getpid();
}

bool pown_open(void) {
    own_files next = {.program = getpid()};
    if (pown_opened()) return true;
    next.memory = open("/proc/self/mem", O_RDONLY | O_CLOEXEC);
    next.marks = open("/proc/self/pagemap", O_RDONLY | O_CLOEXEC);
    next.unmark = open("/proc/self/clear_refs", O_WRONLY | O_CLOEXEC);
    if (next.memory >= 0 && next.marks >= 0 && sysconf(_SC_PAGESIZE) == POWN_PAGE) {
        files = next;
        return true;
    }
    close_one(next.memory);
    close_one(next.marks);
    close_one(next.unmark);
    return false;
}

static bool read_all(int32_t file, uint64_t offset, void *into, size_t size) {
    return pread(file, into, size, (off_t)offset) == (ssize_t)size;
}

bool pown_sys_read_memory(uint64_t offset, void *into, size_t size) {
    return read_all(files.memory, offset, into, size);
}

bool pown_sys_read_marks(uint64_t offset, void *into, size_t size) {
    return read_all(files.marks, offset, into, size);
}

bool pown_give_back(void *pages, size_t size) {
    if (pages == NULL || pown_address(pages) % POWN_PAGE != 0 || size % POWN_PAGE != 0) return false;
    return madvise(pages, size, MADV_DONTNEED) == 0;
}
