#ifndef LIB_DRV_ROOTSETUP_ROOTCLUBPAGE_H
#define LIB_DRV_ROOTSETUP_ROOTCLUBPAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/pageserve/pageserve.h"

enum { ROOT_PAGE_LINKS = 5, ROOT_PAGE_LINK_BYTES = 200, ROOT_PAGE_NOTE_BYTES = 80, ROOT_PAGE_SWITCH_BAD_BYTES = 32, ROOT_PAGE_ROOM_ALIGN = 4096 };

struct root_memory;

enum { ROOT_PAGE_NEED_NONE = 0 };

typedef struct root_page_link {
    core_str_t name;
    core_str_t address;
    uint8_t need;
    uint8_t reserved[7];
} root_page_link;

typedef bool (*root_page_switch_fn)(core_str_t line, uint64_t *bits, char *bad, size_t bad_cap);

typedef struct root_page_facts {
    const struct root_memory *memory;
    evhost *host;
    const root_page_link *links;
    size_t link_count;
    core_str_t note;
    uint64_t off;
    uint64_t press;
} root_page_facts;

typedef struct root_club_page {
    pageserve_asks asks;
    void (*told)(void *context, const root_page_facts *facts);
    bool (*owned)(void *context);
    uint8_t (*need_of)(core_str_t name);
    const struct root_club_page *switched;
    root_page_switch_fn read_off;
    root_page_switch_fn read_press;
    pageserve_presses presses;
    pageserve_text shell;
    const pageserve_file *files;
    size_t file_count;
    const char *files_mark;
    bool (*check)(void *context, char *problem, uint32_t capacity);
    bool (*under_way)(void *context);
    size_t room_bytes;
    size_t room_align;
    int32_t base_offset_s;
    bool viewers;
} root_club_page;

__attribute__((warn_unused_result)) bool root_club_page_seat(root_club_page *seated, const root_club_page *page, void *room, size_t bytes);

#endif
