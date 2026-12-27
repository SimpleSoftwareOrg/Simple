#ifndef APPS_CLUB_CLUBD_PRESS_CLUBD_PRESS_H
#define APPS_CLUB_CLUBD_PRESS_CLUBD_PRESS_H

#include <stdbool.h>

#include "lib/drv/pageserve/pageserve.h"
#include "lib/rt/evhost/evhost.h"

typedef enum clubd_press_family {
    CLUBD_PRESS_KNOWHOW = 0,
    CLUBD_PRESS_POSTING,
    CLUBD_PRESS_NOTIFICATIONS,
    CLUBD_PRESS_COUNT
} clubd_press_family;

typedef bool (*clubd_press_switch)(clubd_press_family family);

void clubd_press_told(evhost *host, clubd_press_switch is_on);
bool clubd_press_begin(void *context, const pageserve_press *press);
pageserve_step clubd_press_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer);
void clubd_press_drop(void *context, const pageserve_press_handle *handle);

#endif
