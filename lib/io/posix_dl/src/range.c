#define _GNU_SOURCE
#include <dlfcn.h>
#include <link.h>
#include <unistd.h>

#include "lib/io/posix_dl/posix_dl.h"

enum { PDL_PART_GAP = 63 };

static bool read_at(const pdl_file *file, uint64_t offset, void *into, size_t size) {
    if (offset > PDL_FILE_MAX) return false;
    return pread(file->copy, into, size, (off_t)offset) == (ssize_t)size;
}

static void widen(pdl_span *span, uintptr_t start, uintptr_t end) {
    if (start < span->start) span->start = start;
    if (end > span->end) span->end = end;
}

static bool begins_to_read(const pdl_file *file, struct link_map **own, ElfW(Ehdr) *head) {
    if (file == NULL || file->handle == NULL || dlinfo(file->handle, RTLD_DI_LINKMAP, own) != 0) return false;
    return read_at(file, 0, head, sizeof *head);
}

static bool parts_of_kind(const pdl_file *file, const ElfW(Ehdr) *head, uint32_t kind, pdl_span *span) {
    *span = (pdl_span){.start = UINTPTR_MAX};
    for (uint32_t index = 0; index < head->e_phnum; index++) {
        ElfW(Phdr) part;
        if (!read_at(file, head->e_phoff + index * sizeof part, &part, sizeof part)) return false;
        if (part.p_type == kind) widen(span, part.p_vaddr, part.p_vaddr + part.p_memsz);
    }
    return true;
}

bool pdl_range(const pdl_file *file, pdl_span *span) {
    pdl_span found;
    struct link_map *own = NULL;
    ElfW(Ehdr) head;
    if (!begins_to_read(file, &own, &head) || !parts_of_kind(file, &head, PT_LOAD, &found) || found.start >= found.end) return false;
    *span = (pdl_span){own->l_addr + found.start, own->l_addr + found.end};
    return true;
}

static bool is_of_the_application(const ElfW(Shdr) *section, pdl_span unwinding) {
    if ((section->sh_flags & SHF_ALLOC) == 0 || (section->sh_flags & SHF_TLS) != 0 || section->sh_size == 0) return false;
    if (section->sh_addr >= unwinding.start && section->sh_addr < unwinding.end) return false;
    return section->sh_type == SHT_PROGBITS || section->sh_type == SHT_NOBITS || section->sh_type == SHT_INIT_ARRAY || section->sh_type == SHT_FINI_ARRAY;
}

static bool add_part(pdl_parts *parts, pdl_span added) {
    pdl_span *last = parts->count > 0 ? &parts->spans[parts->count - 1u] : NULL;
    if (last != NULL && added.start >= last->end && added.start - last->end <= PDL_PART_GAP) {
        last->end = added.end;
        return true;
    }
    if (parts->count == PDL_PARTS) return false;
    parts->spans[parts->count] = added;
    parts->count++;
    return true;
}

bool pdl_parts_of(const pdl_file *file, pdl_parts *parts) {
    pdl_span unwinding;
    struct link_map *own = NULL;
    ElfW(Ehdr) head;
    parts->count = 0;
    if (!begins_to_read(file, &own, &head) || !parts_of_kind(file, &head, PT_GNU_EH_FRAME, &unwinding)) return false;
    for (uint32_t index = 0; index < head.e_shnum; index++) {
        ElfW(Shdr) section;
        if (!read_at(file, head.e_shoff + index * sizeof section, &section, sizeof section)) return false;
        if (!is_of_the_application(&section, unwinding)) continue;
        if (!add_part(parts, (pdl_span){own->l_addr + section.sh_addr, own->l_addr + section.sh_addr + section.sh_size})) return false;
    }
    return parts->count > 0;
}
