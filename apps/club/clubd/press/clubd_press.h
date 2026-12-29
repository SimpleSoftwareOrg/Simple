#ifndef APPS_CLUB_CLUBD_PRESS_CLUBD_PRESS_H
#define APPS_CLUB_CLUBD_PRESS_CLUBD_PRESS_H

#include <stdbool.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/pageserve/pageserve.h"
#include "lib/mod/press/press.h"
#include "lib/rt/evhost/evhost.h"

typedef enum clubd_press_family {
    CLUBD_PRESS_KNOWHOW = 0,
    CLUBD_PRESS_POSTING,
    CLUBD_PRESS_NOTIFICATIONS,
    CLUBD_PRESS_MONEY,
    CLUBD_PRESS_SCREENS,
    CLUBD_PRESS_COUNT
} clubd_press_family;

typedef struct clubd_press_rules {
    bool (*is_on)(clubd_press_family family);
    bool (*is_marked_for)(const pageserve_press *press);
} clubd_press_rules;

void clubd_press_told(evhost *host, const clubd_press_rules *rules);
__attribute__((warn_unused_result)) const press_book *clubd_press_book(void);
void clubd_press_ports(const ports_clock_t *mono, const ports_random_t *random);
__attribute__((warn_unused_result)) bool clubd_press_begin(void *context, const pageserve_press *press);
__attribute__((warn_unused_result)) pageserve_step clubd_press_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer);
void clubd_press_drop(void *context, const pageserve_press_handle *handle);

#endif
