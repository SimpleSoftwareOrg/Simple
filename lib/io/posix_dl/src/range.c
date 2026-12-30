#define _GNU_SOURCE
#include <dlfcn.h>
#include <link.h>
#include <unistd.h>

#include "lib/io/posix_dl/posix_dl.h"

static bool read_at(const pdl_file *file, uint64_t offset, void *into, size_t size) {
    if (offset > PDL_FILE_MAX) return false;
    return pread(file->copy, into, size, (off_t)offset) == (ssize_t)size;
}

static void widen(pdl_span *span, uintptr_t start, uintptr_t end) {
    if (start < span->start) span->start = start;
    if (end > span->end) span->end = end;
}

bool pdl_range(const pdl_file *file, pdl_span *span) {
    pdl_span found = {.start = UINTPTR_MAX};
    struct link_map *own = NULL;
    ElfW(Ehdr) head;
    if (file == NULL || file->handle == NULL || dlinfo(file->handle, RTLD_DI_LINKMAP, &own) != 0) return false;
    if (!read_at(file, 0, &head, sizeof head)) return false;
    for (uint32_t index = 0; index < head.e_phnum; index++) {
        ElfW(Phdr) part;
        if (!read_at(file, head.e_phoff + index * sizeof part, &part, sizeof part)) return false;
        if (part.p_type == PT_LOAD) widen(&found, own->l_addr + part.p_vaddr, own->l_addr + part.p_vaddr + part.p_memsz);
    }
    if (found.start >= found.end) return false;
    *span = found;
    return true;
}
