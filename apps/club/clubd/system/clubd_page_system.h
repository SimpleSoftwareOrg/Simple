#ifndef APPS_CLUB_CLUBD_SYSTEM_CLUBD_PAGE_SYSTEM_H
#define APPS_CLUB_CLUBD_SYSTEM_CLUBD_PAGE_SYSTEM_H

#include <stdint.h>

#include "apps/club/clubd/figures/clubd_figures.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/face/face_collect_day.h"
#include "lib/drv/rootsetup/rootclubpage.h"

typedef struct clubd_page_system {
    clubd_figures figures;
    clubd_plan_desk *plan;
    int64_t taken_utc;
    uint32_t requests;
    uint32_t reserved;
} clubd_page_system;

void clubd_page_system_told(clubd_page_system *held, const root_page_ports *ports, face_day_ask *ask);
__attribute__((warn_unused_result)) uint64_t clubd_page_system_mark(clubd_page_system *held, const root_page_ports *ports, int64_t now_utc);

#endif
