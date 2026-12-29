#include "lib/io/posix_dl/src/alone.h"

#include <elf.h>
#include <stdint.h>
#include <string.h>

enum { PAGE_BYTES = 4096, PLACE_MAX = 1 << 30 };

typedef struct view {
    const unsigned char *bytes;
    size_t size;
} view;

static bool read_at(const view *file, uint64_t offset, void *into, size_t size) {
    if (offset > file->size || size > file->size - offset) return false;
    memcpy(into, file->bytes + offset, size);
    return true;
}

static bool head_holds(const Elf64_Ehdr *head) {
    return memcmp(head->e_ident, ELFMAG, SELFMAG) == 0 && head->e_ident[EI_CLASS] == ELFCLASS64 &&
           head->e_ident[EI_DATA] == ELFDATA2LSB && head->e_type == ET_DYN &&
           head->e_phentsize == sizeof(Elf64_Phdr) && head->e_phnum > 0;
}

static bool part_at(const view *file, const Elf64_Ehdr *head, uint16_t index, Elf64_Phdr *part) {
    if (head->e_phoff > file->size) return false;
    return read_at(file, head->e_phoff + (uint64_t)index * sizeof *part, part, sizeof *part);
}

static bool only_dynamic(const view *file, const Elf64_Ehdr *head, Elf64_Phdr *dynamic) {
    uint32_t found = 0;
    for (uint16_t index = 0; index < head->e_phnum; index++) {
        Elf64_Phdr part;
        if (!part_at(file, head, index, &part)) return false;
        if (part.p_type != PT_DYNAMIC) continue;
        *dynamic = part;
        found++;
    }
    return found == 1;
}

static bool is_beside(const Elf64_Phdr *load, const Elf64_Phdr *dynamic) {
    if (load->p_vaddr >= dynamic->p_vaddr) return load->p_vaddr - dynamic->p_vaddr >= dynamic->p_filesz;
    return dynamic->p_vaddr - load->p_vaddr >= load->p_memsz;
}

static bool is_loaded_as_read(const Elf64_Phdr *load, const Elf64_Phdr *dynamic) {
    if (load->p_vaddr > dynamic->p_vaddr) return false;
    uint64_t within = dynamic->p_vaddr - load->p_vaddr;
    return within <= load->p_filesz && dynamic->p_filesz <= load->p_filesz - within &&
           dynamic->p_offset >= load->p_offset && dynamic->p_offset - load->p_offset == within;
}

static bool lies_in_file(const view *file, const Elf64_Phdr *load) {
    return load->p_offset <= file->size && load->p_filesz <= file->size - load->p_offset;
}

static bool lies_behind(const Elf64_Phdr *load, uint64_t *end) {
    if (load->p_vaddr > PLACE_MAX || load->p_memsz > PLACE_MAX || load->p_filesz > load->p_memsz) return false;
    if (load->p_vaddr % PAGE_BYTES != load->p_offset % PAGE_BYTES) return false;
    if (load->p_vaddr / PAGE_BYTES * PAGE_BYTES < *end) return false;
    *end = load->p_vaddr + load->p_memsz;
    return true;
}

static bool one_load_has(const view *file, const Elf64_Ehdr *head, const Elf64_Phdr *dynamic) {
    uint32_t found = 0;
    uint64_t end = 0;
    for (uint16_t index = 0; index < head->e_phnum; index++) {
        Elf64_Phdr part;
        if (!part_at(file, head, index, &part)) return false;
        if (part.p_type != PT_LOAD) continue;
        if (!lies_in_file(file, &part) || !lies_behind(&part, &end)) return false;
        if (is_beside(&part, dynamic)) continue;
        if (!is_loaded_as_read(&part, dynamic)) return false;
        found++;
    }
    return found == 1;
}

static bool is_refused(const Elf64_Dyn *entry) {
    if (entry->d_tag == DT_FLAGS_1) return (entry->d_un.d_val & DF_1_NODELETE) != 0;
    return entry->d_tag == DT_NEEDED || entry->d_tag == DT_AUXILIARY || entry->d_tag == DT_FILTER;
}

static bool needs_nothing(const view *file, const Elf64_Phdr *dynamic) {
    uint64_t count = dynamic->p_filesz / sizeof(Elf64_Dyn);
    for (uint64_t index = 0; index < count; index++) {
        Elf64_Dyn entry;
        if (!read_at(file, dynamic->p_offset + index * sizeof entry, &entry, sizeof entry)) return false;
        if (entry.d_tag == DT_NULL) return true;
        if (is_refused(&entry)) return false;
    }
    return false;
}

bool pdl_alone(const unsigned char *bytes, size_t size) {
    view file = {.bytes = bytes, .size = size};
    Elf64_Ehdr head;
    Elf64_Phdr dynamic = {0};
    if (!read_at(&file, 0, &head, sizeof head) || !head_holds(&head)) return false;
    if (!only_dynamic(&file, &head, &dynamic) || dynamic.p_offset > size) return false;
    return one_load_has(&file, &head, &dynamic) && needs_nothing(&file, &dynamic);
}
