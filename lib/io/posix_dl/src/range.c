#define _GNU_SOURCE
#include "lib/io/posix_dl/src/range.h"

#include <dlfcn.h>
#include <link.h>
#include <unistd.h>

enum { PDL_PART_GAP = 63 };

static bool read_at(int32_t copy, uint64_t offset, void *into, size_t size) {
    if (offset > PDL_FILE_MAX) return false;
    return pread(copy, into, size, (off_t)offset) == (ssize_t)size;
}

static void widen(pdl_span *span, uintptr_t start, uintptr_t end) {
    if (start < span->start) span->start = start;
    if (end > span->end) span->end = end;
}

static bool begins_to_read(const pdl_file *file, struct link_map **own, ElfW(Ehdr) *head) {
    if (file == NULL || file->handle == NULL || dlinfo(file->handle, RTLD_DI_LINKMAP, own) != 0 || *own == NULL) return false;
    return read_at(file->copy, 0, head, sizeof *head);
}

static bool parts_of_kind(int32_t copy, const ElfW(Ehdr) *head, uint32_t kind, pdl_span *span) {
    *span = (pdl_span){.start = UINTPTR_MAX};
    for (uint32_t index = 0; index < head->e_phnum; index++) {
        ElfW(Phdr) part;
        if (!read_at(copy, head->e_phoff + (uint64_t)index * sizeof part, &part, sizeof part)) return false;
        if (part.p_type == kind) widen(span, part.p_vaddr, part.p_vaddr + part.p_memsz);
    }
    return true;
}

static pdl_span align_span(pdl_span span) {
    return (pdl_span){span.start / PDL_PAGE * PDL_PAGE, (span.end + PDL_PAGE - 1u) / PDL_PAGE * PDL_PAGE};
}

bool pdl_copy_load_span(int32_t copy, bool round_pages, pdl_span *span) {
    ElfW(Ehdr) head;
    pdl_span found;
    if (!read_at(copy, 0, &head, sizeof head)) return false;
    if (!parts_of_kind(copy, &head, PT_LOAD, &found) || found.start >= found.end) return false;
    *span = round_pages ? align_span(found) : found;
    return true;
}

bool pdl_handle_range(void *handle, int32_t copy, bool round_pages, pdl_span *span) {
    struct link_map *own = NULL;
    pdl_span found;
    if (handle == NULL || dlinfo(handle, RTLD_DI_LINKMAP, &own) != 0 || own == NULL) return false;
    if (!pdl_copy_load_span(copy, round_pages, &found)) return false;
    *span = (pdl_span){own->l_addr + found.start, own->l_addr + found.end};
    return true;
}

bool pdl_range(const pdl_file *file, pdl_span *span) {
    if (file == NULL) return false;
    return pdl_handle_range(file->handle, file->copy, false, span);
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
    if (!begins_to_read(file, &own, &head) || !parts_of_kind(file->copy, &head, PT_GNU_EH_FRAME, &unwinding)) return false;
    for (uint32_t index = 0; index < head.e_shnum; index++) {
        ElfW(Shdr) section;
        if (!read_at(file->copy, head.e_shoff + (uint64_t)index * sizeof section, &section, sizeof section)) return false;
        if (!is_of_the_application(&section, unwinding)) continue;
        if (!add_part(parts, (pdl_span){own->l_addr + section.sh_addr, own->l_addr + section.sh_addr + section.sh_size})) return false;
    }
    return parts->count > 0;
}
