#ifndef APPS_CLUB_CLUBD_FIGURES_CLUBD_FIGURES_H
#define APPS_CLUB_CLUBD_FIGURES_CLUBD_FIGURES_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/watch/clubd_watch.h"
#include "apps/club/face/system/system_card.h"
#include "lib/base/core/buf.h"
#include "lib/io/reqtime/sums/timesums.h"
#include "systems/outside/shared/outside_status/outside_status.h"

enum { CLUBD_FIGURES_TITLE_BYTES = 80, CLUBD_FIGURES_FULL_PERCENT = 60 };

typedef void (*clubd_figures_title)(uint8_t kind, core_str_t name, core_buf_t *title);

typedef struct clubd_figures_ask {
    const timesums *sums;
    const watchbook_state *alarms;
    const outside_status_status *outside;
    const clubd_watch_rooms *rooms;
    clubd_figures_title title;
    core_str_t own_page;
    int64_t now_utc;
    bool sums_known;
    uint8_t reserved[7];
} clubd_figures_ask;

typedef struct clubd_figures {
    system_card_facts facts;
    timesums_total all;
    uint32_t classes[TIMESUMS_CLASSES];
    char titles[SYSTEM_CARD_SLOWEST][CLUBD_FIGURES_TITLE_BYTES];
} clubd_figures;

void clubd_figures_take(clubd_figures *held, const clubd_figures_ask *ask);
__attribute__((warn_unused_result)) bool clubd_figures_counts(uint8_t kind);

#endif
