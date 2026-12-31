#ifndef APPS_CLUB_CLUBD_CLUBD_PAGE_DESK_H
#define APPS_CLUB_CLUBD_CLUBD_PAGE_DESK_H

#include <stdbool.h>
#include <stddef.h>

#include "apps/club/clubd/clubd_page.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "lib/base/core/arena.h"
#include "lib/view/pagelook/pagelook.h"
#include "lib/view/words/words.h"

enum { CLUBD_PAGE_NOTES = 2, CLUBD_PAGE_SOURCES = 4, CLUBD_PAGE_FILES = 4 };

typedef struct clubd_page_desk {
    const root_page_ports *ports;
    const root_page_link *links;
    size_t link_count;
    core_str_t note;
    core_str_t name;
    pageserve_read slowest;
    const char *area_words;
    bool viewer;
    screenframe_note notes[CLUBD_PAGE_NOTES];
    screenframe_link shown[ROOT_PAGE_LINKS];
    pagelook_words words[CLUBD_PAGE_SOURCES];
    char title[WORDS_LONG_DAY_BYTES];
    char clock[WORDS_CLOCK_BYTES];
    pagelook look;
    clubd_page_reads_room reads;
    _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char arena[PAGELOOK_ARENA_BYTES];
} clubd_page_desk;

extern const pageserve_file clubd_page_files[CLUBD_PAGE_FILES];

void clubd_page_told(void *context, const root_page_facts *facts);
__attribute__((warn_unused_result)) bool clubd_page_owned(void *context);
__attribute__((warn_unused_result)) pageserve_person clubd_page_person(void *context, core_str_t email);
__attribute__((warn_unused_result)) bool clubd_page_begin(void *context, const pageserve_ask *ask);
__attribute__((warn_unused_result)) pageserve_step clubd_page_step(void *context, core_buf_t *lines);
void clubd_page_drop(void *context);
__attribute__((warn_unused_result)) core_str_t clubd_page_name(void *context);
__attribute__((warn_unused_result)) pageserve_read clubd_page_slowest(void *context);

#endif
