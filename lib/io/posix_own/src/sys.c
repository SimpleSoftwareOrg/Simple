#define _GNU_SOURCE
#include <fcntl.h>
#include <link.h>
#include <sys/auxv.h>
#include <sys/mman.h>
#include <unistd.h>

#include "lib/io/posix_own/src/own_internal.h"

typedef struct pown_heads {
    ElfW(Phdr) parts[POWN_HEADS];
    uint64_t count;
    uint64_t moved;
} pown_heads;

static bool heads_read(const pown_reader *reader, pown_heads *heads) {
    const uint64_t place = getauxval(AT_PHDR);
    heads->count = getauxval(AT_PHNUM);
    if (place == 0 || heads->count > POWN_HEADS) return false;
    if (!pown_sys_read(reader->memory, place, heads->parts, heads->count * sizeof heads->parts[0])) return false;
    for (uint64_t index = 0; index < heads->count; index++) {
        if (heads->parts[index].p_type != PT_PHDR) continue;
        heads->moved = place - heads->parts[index].p_vaddr;
        return true;
    }
    return false;
}

bool pown_sys_segments(const pown_reader *reader, pown_segments *segments) {
    static pown_heads heads;
    *segments = (pown_segments){.count = 0};
    if (!heads_read(reader, &heads)) return false;
    for (uint64_t index = 0; index < heads.count; index++) {
        const ElfW(Phdr) *part = &heads.parts[index];
        if (part->p_type != PT_LOAD || (part->p_flags & PF_W) == 0) continue;
        if (segments->count == POWN_SEGMENTS) return false;
        segments->spans[segments->count] = (pown_span){heads.moved + part->p_vaddr, heads.moved + part->p_vaddr + part->p_memsz};
        segments->count++;
    }
    return segments->count > 0;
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
