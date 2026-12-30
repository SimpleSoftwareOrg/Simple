#define _GNU_SOURCE
#include <fcntl.h>
#include <link.h>
#include <sys/mman.h>
#include <unistd.h>

#include "lib/io/posix_own/src/own_internal.h"

static int keep_segments(struct dl_phdr_info *program, size_t size, void *context) {
    pown_segments *segments = context;
    (void)size;
    segments->whole = true;
    for (uint32_t index = 0; index < program->dlpi_phnum; index++) {
        const ElfW(Phdr) *part = &program->dlpi_phdr[index];
        if (part->p_type != PT_LOAD || (part->p_flags & PF_W) == 0) continue;
        if (segments->count == POWN_SEGMENTS) segments->whole = false;
        if (segments->count == POWN_SEGMENTS) break;
        segments->spans[segments->count].start = program->dlpi_addr + part->p_vaddr;
        segments->spans[segments->count].end = program->dlpi_addr + part->p_vaddr + part->p_memsz;
        segments->count++;
    }
    return 1;
}

bool pown_sys_segments(pown_segments *segments) {
    *segments = (pown_segments){.count = 0};
    return dl_iterate_phdr(keep_segments, segments) == 1 && segments->whole && segments->count > 0;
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
