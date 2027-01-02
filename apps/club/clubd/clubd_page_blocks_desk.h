#ifndef APPS_CLUB_CLUBD_CLUBD_PAGE_BLOCKS_DESK_H
#define APPS_CLUB_CLUBD_CLUBD_PAGE_BLOCKS_DESK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/clubd_page_desk.h"
#include "apps/club/clubd/clubd_page_kept.h"
#include "apps/club/clubd/live/clubd_page_live.h"
#include "apps/club/clubd/system/clubd_page_system.h"
#include "apps/club/clubd/plan/clubd_page_next.h"
#include "apps/club/clubd/plan/clubd_page_plan_desk.h"
#include "apps/club/clubd/press/clubd_press_desk.h"
#include "apps/club/clubd/press_ends/press_ends_desk.h"
#include "apps/club/face/face_collect_posts.h"
#include "lib/view/pageblocks/pageblocks.h"
#include "lib/view/screenfile/shelf/screenshelf.h"

enum { CLUBD_BLOCKS_KEPT_BYTES = PAGESERVE_AT_BYTES + PAGESERVE_HOLDS_BYTES + EDGETOKEN_EMAIL_BYTES, CLUBD_BLOCKS_FILES = 10 };

typedef enum { CLUBD_SEAT_FREE = 0, CLUBD_SEAT_BLOCKS, CLUBD_SEAT_WAITS, CLUBD_SEAT_FIRST } clubd_blocks_turn;

typedef struct clubd_blocks_seat {
    pageblocks look;
    pageserve_ask kept;
    core_str_t name;
    pageserve_read slowest;
    clubd_blocks_turn turn;
    uint32_t person;
    clubd_plan_sources sources;
    uint32_t plans;
    uint64_t changes;
    bool looked;
    bool viewer;
    press_ends_seat ends;
    clubd_page_night_fill night;
    clubd_page_next_room next;
    char kept_bytes[CLUBD_BLOCKS_KEPT_BYTES];
} clubd_blocks_seat;

typedef struct clubd_blocks_desk {
    clubd_plan_desk *plan;
    clubd_page_desk *first;
    clubd_plan_facts facts;
    uint64_t press_bits;
    uint64_t off_bits;
    uint32_t seated;
    uint32_t reads;
    bool bound;
    face_day_scratch scratch;
    clubd_page_kept kept;
    clubd_page_system system;
    screenshelf shelf;
    clubd_press_desk press;
    press_ends_desk ends;
    char title[POSTING_SHEETS_TITLE_BYTES];
    clubd_page_live live;
    clubd_blocks_seat seats[PAGESERVE_CONNECTIONS];
    _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char arena[PAGEBLOCKS_ARENA_BYTES];
} clubd_blocks_desk;

extern const root_line clubd_blocks_line;
extern const pageserve_file clubd_blocks_files[CLUBD_BLOCKS_FILES];

void clubd_blocks_told(void *context, const root_page_facts *facts);
__attribute__((warn_unused_result)) bool clubd_blocks_owned(void *context);
__attribute__((warn_unused_result)) pageserve_person clubd_blocks_person(void *context, core_str_t email);
void clubd_blocks_turn_to(void *context, uint32_t place);
__attribute__((warn_unused_result)) bool clubd_blocks_begin(void *context, const pageserve_ask *ask);
__attribute__((warn_unused_result)) pageserve_step clubd_blocks_step(void *context, core_buf_t *lines);
void clubd_blocks_drop(void *context);
__attribute__((warn_unused_result)) core_str_t clubd_blocks_name(void *context);
__attribute__((warn_unused_result)) pageserve_read clubd_blocks_slowest(void *context);
__attribute__((warn_unused_result)) bool clubd_blocks_none(const clubd_blocks_desk *desk, clubd_blocks_turn turn);
__attribute__((warn_unused_result)) bool clubd_blocks_check_in(clubd_screens_room *screens, size_t room, char *problem, uint32_t capacity);

#endif
