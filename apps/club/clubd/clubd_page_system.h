#ifndef APPS_CLUB_CLUBD_CLUBD_PAGE_SYSTEM_H
#define APPS_CLUB_CLUBD_CLUBD_PAGE_SYSTEM_H

#include <stdint.h>

#include "apps/club/clubd/figures/clubd_figures.h"
#include "lib/drv/rootsetup/rootsetup.h"

typedef struct clubd_page_system {
    clubd_figures figures;
    int64_t taken_utc;
    uint32_t requests;
    uint32_t reserved;
} clubd_page_system;

__attribute__((warn_unused_result)) const system_card_facts *clubd_page_system_of(clubd_page_system *held, const root_memory *memory, int64_t now_utc);

#endif
