#ifndef APPS_CLUB_CLUBD_PRESS_ENDS_PRESS_ENDS_DESK_H
#define APPS_CLUB_CLUBD_PRESS_ENDS_PRESS_ENDS_DESK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/press/clubd_press_desk.h"
#include "apps/club/clubd/press_ends/press_ends.h"
#include "lib/drv/pageserve/pageserve.h"
#include "lib/drv/rootsetup/rootclubpage.h"
#include "lib/view/may/may.h"

typedef struct press_ends_host {
    const void *(*state)(const root_page_ports *ports, const char *name, size_t bytes);
    bool (*rights)(const root_page_ports *ports, uint32_t person, may_person *rights);
    bool (*is_off)(const void *context, const char *page);
    bool (*is_on)(const void *context, clubd_press_family family);
    const void *context;
} press_ends_host;

typedef struct press_ends_seat {
    uint32_t bytes;
    char text[PRESS_ENDS_BYTES];
} press_ends_seat;

typedef struct press_ends_desk {
    press_ends_host host;
    const clubd_press_desk *press;
    const root_page_ports *ports;
    face_day_scratch *scratch;
} press_ends_desk;

void press_ends_begin(press_ends_desk *desk, press_ends_seat *seat, const pageserve_ask *ask);
__attribute__((warn_unused_result)) pageserve_step press_ends_finish(const press_ends_seat *seat, pageserve_step step, core_buf_t *lines);
__attribute__((warn_unused_result)) bool press_ends_marked(const press_ends_desk *desk, uint32_t person, const uint8_t *who);
__attribute__((warn_unused_result)) bool press_ends_me(const press_ends_desk *desk, uint32_t person, core_buf_t *signs);

#endif
