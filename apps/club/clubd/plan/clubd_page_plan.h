#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_PLAN_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_PLAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/plan/clubd_page_try.h"
#include "apps/club/face/keycard/keycard.h"
#include "lib/base/core/arena.h"
#include "lib/drv/rootsetup/rootsetup.h"
#include "lib/view/pageblocks/pageblocks.h"
#include "lib/view/screenfile/shelf/screenshelf.h"

typedef struct clubd_plan_facts {
    const root_memory *memory;
    const root_page_link *links;
    size_t link_count;
    core_str_t note;
    const keycard_ask *keys;
    screenshelf *shelf;
    clubd_try tried;
    bool viewer;
    bool works_tonight;
    bool costs;
    bool knowhow_pressed;
    bool posts_closed;
    uint8_t reserved[3];
} clubd_plan_facts;

enum { CLUBD_PLAN_OFF_NAMES = 8 };

extern pageblocks_rules clubd_plan_rules;
extern const char *const clubd_plan_off_names[CLUBD_PLAN_OFF_NAMES];

__attribute__((warn_unused_result)) bool clubd_plan_fresh(const screenbook_book *book);
__attribute__((warn_unused_result)) uint64_t clubd_plan_changes(void);
__attribute__((warn_unused_result)) const pageaddress_row *clubd_plan_row(const char *page);
void clubd_plan_off_set(uint64_t off_bits);
__attribute__((warn_unused_result)) bool clubd_plan_page_off(const char *page);
__attribute__((warn_unused_result)) bool clubd_plan_costs_off(void);
__attribute__((warn_unused_result)) core_str_t clubd_plan_name(core_str_t address);

__attribute__((warn_unused_result)) const may_person *clubd_plan_asker(const may_asking *asking);
__attribute__((warn_unused_result)) bool clubd_plan_leads(const may_asking *asking, const pageaddress_row *page);
__attribute__((warn_unused_result)) pageblocks_found clubd_plan_page(const clubd_plan_facts *facts, const pageaddress *address, const pageblocks_ask *ask,
                                                                     pageblocks_plan *plan);
__attribute__((warn_unused_result)) bool clubd_plan_tried(const clubd_plan_facts *facts, const pageblocks_ask *ask, pageblocks_plan *plan);
__attribute__((warn_unused_result)) bool clubd_plan_shows_tonight(core_str_t address);
__attribute__((warn_unused_result)) bool clubd_plan_shows_posts(core_str_t address);
__attribute__((warn_unused_result)) uint32_t clubd_plan_homes(const char *page);
__attribute__((warn_unused_result)) uint32_t clubd_plan_homes_at(core_str_t address, const clubd_try *tried, screenshelf *shelf);
void clubd_plan_keys(pageblocks_plan *plan, const bool *says);
void clubd_plan_posts(pageblocks_plan *plan, bool reads_posts);

#endif
