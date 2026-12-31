#ifndef LIB_DRV_ROOTPAGES_ROOTPAGES_H
#define LIB_DRV_ROOTPAGES_ROOTPAGES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/rootsetup/rootsetup.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

enum { ROOT_PAGES_OTHER_PORTS = 5, ROOT_PAGES_OTHER_ORIGINS = ROOT_ORIGINS + 2, ROOT_PAGES_OTHER_AUDIENCES = 2 };

extern const char root_pages_off[];
extern const char root_pages_need[];
extern const char root_pages_room[];
extern const char root_pages_serving[];
extern const char *const root_pages_link_names[ROOT_PAGE_LINKS];

typedef struct root_pages_lines {
    core_str_t port;
    core_str_t origin;
    core_str_t audience;
    core_str_t links;
    core_str_t note;
    core_str_t viewer;
    core_str_t blocks;
} root_pages_lines;

typedef struct root_pages_around {
    core_str_t issuer;
    core_str_t origins[ROOT_PAGES_OTHER_ORIGINS];
    core_str_t audiences[ROOT_PAGES_OTHER_AUDIENCES];
    uint16_t ports[ROOT_PAGES_OTHER_PORTS];
} root_pages_around;

typedef struct root_pages_verdict {
    const char *problem;
    uint16_t port;
} root_pages_verdict;

typedef enum root_pages_choice {
    ROOT_PAGES_FIRST = 0,
    ROOT_PAGES_SWITCHED,
    ROOT_PAGES_UNCLEAR
} root_pages_choice;

typedef struct root_pages_part {
    core_str_t address;
    core_str_t need;
    uint32_t place;
    uint32_t name;
    bool good;
    bool has_need;
    bool needs_origin;
} root_pages_part;

__attribute__((warn_unused_result)) root_pages_verdict root_pages_judge(const root_pages_lines *lines, const root_pages_around *around);
__attribute__((warn_unused_result)) bool root_pages_link_next(core_str_t *rest, uint32_t *seen, root_pages_part *part);
__attribute__((warn_unused_result)) bool root_pages_needs_known(core_str_t links, uint8_t (*need_of)(core_str_t name));
__attribute__((warn_unused_result)) root_pages_choice root_pages_chosen(core_str_t blocks);
__attribute__((warn_unused_result)) bool root_pages_note_sound(core_str_t note);
__attribute__((warn_unused_result)) bool root_pages_viewer_sound(core_str_t viewer, core_str_t reader, core_str_t desk, core_str_t inbox);

__attribute__((warn_unused_result)) webhead_site root_pages_site(const root_memory *memory);
void root_pages_take(const root_crew *crew, const root_club_page *page);
void root_pages_seat(const root_crew *crew, const root_driver_spec *drivers, uint8_t count);
void root_pages_start(const root_crew *crew, const signin_store *(*signin_keys)(void *context));
void root_pages_open(const root_crew *crew);
void root_pages_end(const root_crew *crew);

#endif
