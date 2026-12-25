#ifndef LIB_DRV_ROOTSETUP_ROOTCLUBPAGE_H
#define LIB_DRV_ROOTSETUP_ROOTCLUBPAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/pageserve/pageserve.h"

enum { ROOT_PAGE_LINKS = 4, ROOT_PAGE_LINK_BYTES = 200, ROOT_PAGE_NOTE_BYTES = 80 };

struct root_memory;

typedef struct root_page_link {
    core_str_t name;
    core_str_t address;
} root_page_link;

typedef struct root_page_facts {
    const struct root_memory *memory;
    const root_page_link *links;
    size_t link_count;
    core_str_t note;
} root_page_facts;

typedef struct root_club_page {
    pageserve_asks asks;
    void (*told)(void *context, const root_page_facts *facts);
    bool (*owned)(void *context);
    pageserve_text shell;
    const pageserve_file *files;
    size_t file_count;
    const char *files_mark;
    int32_t base_offset_s;
    bool viewers;
} root_club_page;

#endif
