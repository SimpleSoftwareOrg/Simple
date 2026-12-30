#define _GNU_SOURCE
#include <dlfcn.h>
#include <link.h>

#include "lib/io/posix_dl/posix_dl.h"

typedef struct wanted {
    uintptr_t base;
    pdl_span span;
} wanted;

static int widen(struct dl_phdr_info *loaded, size_t size, void *context) {
    wanted *file = context;
    (void)size;
    if (loaded->dlpi_addr != file->base) return 0;
    for (uint32_t index = 0; index < loaded->dlpi_phnum; index++) {
        const ElfW(Phdr) *part = &loaded->dlpi_phdr[index];
        uintptr_t start = loaded->dlpi_addr + part->p_vaddr;
        if (part->p_type != PT_LOAD) continue;
        if (start < file->span.start) file->span.start = start;
        if (start + part->p_memsz > file->span.end) file->span.end = start + part->p_memsz;
    }
    return 1;
}

bool pdl_range(const pdl_file *file, pdl_span *span) {
    wanted found = {.span = {.start = UINTPTR_MAX}};
    struct link_map *own = NULL;
    if (file == NULL || file->handle == NULL || dlinfo(file->handle, RTLD_DI_LINKMAP, &own) != 0) return false;
    found.base = own->l_addr;
    if (dl_iterate_phdr(widen, &found) != 1 || found.span.start >= found.span.end) return false;
    *span = found.span;
    return true;
}
