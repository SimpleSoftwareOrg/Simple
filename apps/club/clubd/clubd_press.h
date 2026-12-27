#ifndef APPS_CLUB_CLUBD_CLUBD_PRESS_H
#define APPS_CLUB_CLUBD_CLUBD_PRESS_H

#include <stdbool.h>

#include "lib/drv/pageserve/pageserve.h"
#include "lib/rt/evhost/evhost.h"

void clubd_press_told(evhost *host);
bool clubd_press_begin(void *context, const pageserve_press *press);
pageserve_step clubd_press_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer);
void clubd_press_drop(void *context, const pageserve_press_handle *handle);

#endif
