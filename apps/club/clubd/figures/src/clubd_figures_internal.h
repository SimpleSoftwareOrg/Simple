#ifndef APPS_CLUB_CLUBD_FIGURES_SRC_CLUBD_FIGURES_INTERNAL_H
#define APPS_CLUB_CLUBD_FIGURES_SRC_CLUBD_FIGURES_INTERNAL_H

#include "apps/club/clubd/figures/clubd_figures.h"

enum { FIGURES_DAY_S = 86400, FIGURES_HOUR_S = 3600, FIGURES_HUNDRED = 100 };

__attribute__((warn_unused_result)) bool clubd_figures_read(const clubd_figures_ask *ask, int64_t day);
void clubd_figures_requests(clubd_figures *held, const clubd_figures_ask *ask, int64_t today);
void clubd_figures_shares(clubd_figures *held);
void clubd_figures_slowest(clubd_figures *held, const clubd_figures_ask *ask, const timesums_day *day);
void clubd_figures_outside(clubd_figures *held, const clubd_figures_ask *ask);
void clubd_figures_tables(clubd_figures *held, const clubd_figures_ask *ask);

#endif
