#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_PLAN_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_PLAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/face/keycard/keycard.h"
#include "lib/base/core/arena.h"
#include "lib/drv/rootsetup/rootsetup.h"
#include "lib/view/pageblocks/pageblocks.h"
#include "lib/view/screenmerge/screenmerge.h"

typedef struct clubd_plan_facts {
    const root_memory *memory;
    const root_page_link *links;
    size_t link_count;
    core_str_t note;
    const keycard_ask *keys;
    bool viewer;
    bool works_tonight;
    bool costs;
    uint8_t reserved[5];
} clubd_plan_facts;

enum { CLUBD_PLAN_OFF_NAMES = 8 };

typedef struct clubd_plan_column_counts {
    uint32_t kept;
    uint32_t side;
    uint32_t beside;
    uint32_t broad;
} clubd_plan_column_counts;

extern const pageblocks_rules clubd_plan_rules;
extern const char *const clubd_plan_off_names[CLUBD_PLAN_OFF_NAMES];

void clubd_plan_off_set(uint64_t off_bits);
__attribute__((warn_unused_result)) bool clubd_plan_page_off(const char *page);
__attribute__((warn_unused_result)) bool clubd_plan_costs_off(void);
__attribute__((warn_unused_result)) const char *clubd_plan_unbound(unsigned char *bytes, size_t capacity, bool knowhow_pressed);
__attribute__((warn_unused_result)) core_str_t clubd_plan_name(core_str_t address);

__attribute__((warn_unused_result)) const may_person *clubd_plan_asker(const may_asking *asking);
__attribute__((warn_unused_result)) bool clubd_plan_leads(const may_asking *asking, const pageaddress_row *page);
__attribute__((warn_unused_result)) pageblocks_found clubd_plan_page(const clubd_plan_facts *facts, const pageaddress *address, const pageblocks_ask *ask,
                                                                     pageblocks_plan *plan);
__attribute__((warn_unused_result)) bool clubd_plan_shows_tonight(core_str_t address);
__attribute__((warn_unused_result)) bool clubd_plan_shows_posts(core_str_t address);
__attribute__((warn_unused_result)) uint32_t clubd_plan_homes(const char *page);
__attribute__((warn_unused_result)) uint32_t clubd_plan_homes_at(core_str_t address);
void clubd_plan_keys(pageblocks_plan *plan, const bool *says);
void clubd_plan_posts(pageblocks_plan *plan, bool reads_posts);
__attribute__((warn_unused_result)) bool clubd_plan_kept(const clubd_plan_facts *facts, const char *page, bool outside, const screenmerge_block *laid);
__attribute__((warn_unused_result)) clubd_plan_column_counts clubd_plan_count_columns(const clubd_plan_facts *facts, const char *page, bool outside,
                                                                                      const screenmerge_page *laid);

#endif
