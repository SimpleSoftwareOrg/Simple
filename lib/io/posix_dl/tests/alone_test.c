#include <elf.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_dl/posix_dl.h"
#include "lib/io/posix_dl/src/alone.h"
#include "lib/io/posix_dl/tests/dl_kit.h"

enum { PAGE = 4096, SPARE = 64 };

typedef struct small_file {
    Elf64_Ehdr head;
    Elf64_Phdr parts[3];
    Elf64_Dyn entries[3];
    unsigned char spare[SPARE];
} small_file;

static small_file box;

static void plain(void) {
    uint64_t dynamic = offsetof(small_file, entries);
    memset(&box, 0, sizeof box);
    box.head = (Elf64_Ehdr){.e_type = ET_DYN, .e_machine = EM_X86_64, .e_version = EV_CURRENT,
                            .e_phoff = offsetof(small_file, parts), .e_ehsize = sizeof(Elf64_Ehdr),
                            .e_phentsize = sizeof(Elf64_Phdr), .e_phnum = 3};
    memcpy(box.head.e_ident, ELFMAG, SELFMAG);
    box.head.e_ident[EI_CLASS] = ELFCLASS64;
    box.head.e_ident[EI_DATA] = ELFDATA2LSB;
    box.parts[0] = (Elf64_Phdr){.p_type = PT_LOAD, .p_filesz = sizeof box, .p_memsz = sizeof box};
    box.parts[1] = (Elf64_Phdr){.p_type = PT_DYNAMIC, .p_offset = dynamic, .p_vaddr = dynamic,
                                .p_filesz = sizeof box.entries, .p_memsz = sizeof box.entries};
    box.entries[0] = (Elf64_Dyn){.d_tag = DT_FLAGS_1, .d_un.d_val = DF_1_NOW};
}

static bool taken(void) { return pdl_alone((const unsigned char *)&box, sizeof box); }

static pdl_result opened(void) {
    static pdl_file file;
    dl_kit_order asked;
    dl_kit_part part = {(const unsigned char *)&box, sizeof box};
    int32_t source = dl_kit_file(part);
    dl_kit_ask(&asked, source, part);
    pdl_result result = pdl_open(&file, &asked.order);
    dl_kit_shut(source);
    return result;
}

static void t_a_file_that_needs_a_library_is_refused_before_it_is_opened(ctest_t *test) {
    static const int64_t tags[] = {DT_NEEDED, DT_AUXILIARY, DT_FILTER};
    CHECK(test, pdl_alone(dl_kit_add().bytes, dl_kit_add().size));
    plain();
    CHECK(test, taken());
    for (size_t index = 0; index < sizeof tags / sizeof tags[0]; index++) {
        plain();
        box.entries[1].d_tag = tags[index];
        CHECK(test, !taken());
        CHECK_EQ_U64(test, opened(), PDL_SHAPE);
    }
}

static void t_a_file_that_would_stay_is_refused(ctest_t *test) {
    plain();
    box.entries[0].d_un.d_val |= DF_1_NODELETE;
    CHECK(test, !taken());
}

static void t_what_is_read_is_what_the_loader_reads(ctest_t *test) {
    plain();
    box.parts[1].p_vaddr += sizeof(Elf64_Dyn);
    box.parts[1].p_filesz -= sizeof(Elf64_Dyn);
    CHECK(test, !taken());
    plain();
    box.parts[2] = box.parts[1];
    CHECK(test, !taken());
    plain();
    box.parts[2] = box.parts[0];
    CHECK(test, !taken());
    plain();
    box.parts[0].p_type = PT_NOTE;
    CHECK(test, !taken());
    plain();
    box.entries[1].d_tag = DT_DEBUG;
    box.entries[2].d_tag = DT_DEBUG;
    CHECK(test, !taken());
}

static void t_no_segment_shares_a_page_with_another(ctest_t *test) {
    static const Elf64_Phdr wrong[] = {
        {.p_type = PT_LOAD, .p_offset = 8, .p_vaddr = PAGE - 8, .p_filesz = 8, .p_memsz = 8},
        {.p_type = PT_LOAD, .p_offset = 16, .p_vaddr = PAGE + 8, .p_filesz = 8, .p_memsz = 8},
        {.p_type = PT_LOAD, .p_offset = 0, .p_vaddr = 0, .p_filesz = 8, .p_memsz = 0},
        {.p_type = PT_LOAD, .p_offset = 0, .p_vaddr = PAGE, .p_filesz = 8, .p_memsz = 0},
        {.p_type = PT_LOAD, .p_offset = 0, .p_vaddr = (uint64_t)1 << 40, .p_filesz = 8, .p_memsz = 8},
        {.p_type = PT_LOAD, .p_offset = 0, .p_vaddr = PAGE, .p_filesz = 8, .p_memsz = UINT64_MAX},
    };
    plain();
    box.parts[2] = (Elf64_Phdr){.p_type = PT_LOAD, .p_offset = 0, .p_vaddr = PAGE, .p_filesz = 8, .p_memsz = PAGE};
    CHECK(test, taken());
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        box.parts[2] = wrong[index];
        CHECK(test, !taken());
    }
    box.parts[2] = box.parts[0];
    box.parts[0] = (Elf64_Phdr){.p_type = PT_LOAD, .p_offset = 0, .p_vaddr = PAGE, .p_filesz = 8, .p_memsz = 8};
    CHECK(test, !taken());
}

static void t_a_segment_beside_the_table_on_its_page_is_refused(ctest_t *test) {
    uint64_t spare = offsetof(small_file, spare);
    plain();
    box.parts[0].p_filesz = spare;
    box.parts[0].p_memsz = spare;
    CHECK(test, taken());
    box.parts[2] = (Elf64_Phdr){.p_type = PT_LOAD, .p_offset = spare, .p_vaddr = spare, .p_filesz = SPARE, .p_memsz = SPARE};
    CHECK(test, !taken());
    box.parts[2].p_vaddr += PAGE;
    CHECK(test, taken());
    box.parts[0].p_memsz = PAGE + 1;
    CHECK(test, !taken());
}

static void t_another_sort_of_file_is_refused(ctest_t *test) {
    plain();
    box.head.e_ident[EI_CLASS] = ELFCLASS32;
    CHECK(test, !taken());
    plain();
    box.head.e_ident[EI_DATA] = ELFDATA2MSB;
    CHECK(test, !taken());
    plain();
    box.head.e_type = ET_EXEC;
    CHECK(test, !taken());
    plain();
    box.head.e_phentsize = sizeof(Elf64_Phdr) + 8;
    CHECK(test, !taken());
}

static void t_no_length_and_no_offset_leads_out_of_the_file(ctest_t *test) {
    static unsigned char room[sizeof(small_file)];
    plain();
    for (size_t size = 0; size < sizeof box; size++) {
        unsigned char *end = room + sizeof room - size;
        memcpy(end, &box, size);
        CHECK(test, !pdl_alone(end, size));
    }
    plain();
    box.head.e_phoff = UINT64_MAX - 8;
    CHECK(test, !taken());
    plain();
    box.head.e_phnum = UINT16_MAX;
    CHECK(test, !taken());
    plain();
    box.parts[1].p_offset = UINT64_MAX - 8;
    CHECK(test, !taken());
    plain();
    box.parts[1].p_filesz = UINT64_MAX;
    CHECK(test, !taken());
}

CTEST_SUITE("alone",
            {"a_file_that_needs_a_library_is_refused_before_it_is_opened",
             t_a_file_that_needs_a_library_is_refused_before_it_is_opened},
            {"a_file_that_would_stay_is_refused", t_a_file_that_would_stay_is_refused},
            {"what_is_read_is_what_the_loader_reads", t_what_is_read_is_what_the_loader_reads},
            {"no_segment_shares_a_page_with_another", t_no_segment_shares_a_page_with_another},
            {"a_segment_beside_the_table_on_its_page_is_refused", t_a_segment_beside_the_table_on_its_page_is_refused},
            {"another_sort_of_file_is_refused", t_another_sort_of_file_is_refused},
            {"no_length_and_no_offset_leads_out_of_the_file", t_no_length_and_no_offset_leads_out_of_the_file})
