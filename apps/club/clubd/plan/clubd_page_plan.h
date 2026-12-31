#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_PLAN_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_PLAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/plan/clubd_page_try.h"
#include "apps/club/face/keycard/keycard.h"
#include "lib/base/core/arena.h"
#include "lib/drv/rootsetup/rootclubpage.h"
#include "lib/view/pageblocks/pageblocks.h"
#include "lib/view/screenfile/shelf/screenshelf.h"

typedef struct clubd_plan_facts {
    const root_page_ports *ports;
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

typedef struct clubd_plan_asked {
    const clubd_plan_facts *facts;
    const pageaddress *address;
    const pageblocks_ask *ask;
} clubd_plan_asked;

typedef struct clubd_plan_desk clubd_plan_desk;

enum { CLUBD_PLAN_OFF_COSTS = 7, CLUBD_PLAN_SYSTEM_ON = 8, CLUBD_PLAN_OFF_NAMES = 9 };

enum { CLUBD_PLAN_OUTSIDE_SYSTEM = 1u << 0, CLUBD_PLAN_OUTSIDE_KEYS = 1u << 1 };

typedef struct clubd_plan_sources {
    uint32_t homes;
    uint32_t outside;
} clubd_plan_sources;

extern pageblocks_rules clubd_plan_rules;
extern const char *const clubd_plan_off_names[CLUBD_PLAN_OFF_NAMES];

__attribute__((warn_unused_result)) bool clubd_plan_fresh_in(clubd_plan_desk *desk, const screenbook_book *book);
__attribute__((warn_unused_result)) uint64_t clubd_plan_changes(const clubd_plan_desk *desk);
void clubd_plan_look_in(clubd_plan_desk *desk, const clubd_try *tried);
void clubd_plan_looked_in(clubd_plan_desk *desk);
__attribute__((warn_unused_result)) const pageaddress_row *clubd_plan_row_in(clubd_plan_desk *desk, const char *page);
void clubd_plan_off_set_in(clubd_plan_desk *desk, uint64_t off_bits);
__attribute__((warn_unused_result)) bool clubd_plan_page_off(clubd_plan_desk *desk, const char *page);
__attribute__((warn_unused_result)) bool clubd_plan_costs_off(const clubd_plan_desk *desk);
__attribute__((warn_unused_result)) core_str_t clubd_plan_name(clubd_plan_desk *desk, core_str_t address);

__attribute__((warn_unused_result)) const may_person *clubd_plan_asker(const may_asking *asking);
__attribute__((warn_unused_result)) bool clubd_plan_leads_in(clubd_plan_desk *desk, const may_asking *asking, const pageaddress_row *page);
__attribute__((warn_unused_result)) pageblocks_found clubd_plan_page_in(clubd_plan_desk *desk, const clubd_plan_asked *asked, pageblocks_plan *plan);
__attribute__((warn_unused_result)) bool clubd_plan_shows_tonight(clubd_plan_desk *desk, core_str_t address);
__attribute__((warn_unused_result)) bool clubd_plan_shows_posts(clubd_plan_desk *desk, core_str_t address);
__attribute__((warn_unused_result)) uint32_t clubd_plan_homes_in(clubd_plan_desk *desk, const char *page);
__attribute__((warn_unused_result)) clubd_plan_sources clubd_plan_sources_at_in(clubd_plan_desk *desk, core_str_t address, const clubd_try *tried,
                                                                                screenshelf *shelf);
__attribute__((warn_unused_result)) uint32_t clubd_plan_homes_at_in(clubd_plan_desk *desk, core_str_t address, const clubd_try *tried, screenshelf *shelf);

__attribute__((warn_unused_result)) clubd_plan_desk *clubd_plan_held(void);
__attribute__((warn_unused_result)) bool clubd_plan_fresh(const screenbook_book *book);
__attribute__((warn_unused_result)) const pageaddress_row *clubd_plan_row(const char *page);
void clubd_plan_look(const clubd_try *tried);
void clubd_plan_looked(void);
void clubd_plan_off_set(uint64_t off_bits);
__attribute__((warn_unused_result)) bool clubd_plan_leads(const may_asking *asking, const pageaddress_row *page);
__attribute__((warn_unused_result)) pageblocks_found clubd_plan_page(const clubd_plan_facts *facts, const pageaddress *address, const pageblocks_ask *ask,
                                                                     pageblocks_plan *plan);
__attribute__((warn_unused_result)) uint32_t clubd_plan_homes(const char *page);
__attribute__((warn_unused_result)) uint32_t clubd_plan_homes_at(core_str_t address, const clubd_try *tried, screenshelf *shelf);

void clubd_plan_keys(pageblocks_plan *plan, const keycard_ask *shown);
void clubd_plan_posts(pageblocks_plan *plan, bool reads_posts);

#endif
