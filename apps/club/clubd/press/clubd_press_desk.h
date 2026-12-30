#ifndef APPS_CLUB_CLUBD_PRESS_CLUBD_PRESS_DESK_H
#define APPS_CLUB_CLUBD_PRESS_CLUBD_PRESS_DESK_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/press/clubd_press.h"
#include "apps/club/clubd/press_ask/press_ask_desk.h"
#include "apps/club/clubd/press_form/press_form_desk.h"

enum { CLUBD_PRESS_ARGS_BYTES = PRESS_FORM_ARGS_MAX };

typedef struct clubd_press_facts {
    const root_page_ports *ports;
    clubd_screens_room *screens;
    clubd_press_rules rules;
} clubd_press_facts;

typedef struct clubd_press_seat {
    pageserve_press_handle handle;
    const char *outcome;
    const char *closed;
    press_asked asked;
    uint32_t args_bytes;
    bool taken;
    uint8_t reserved[3];
    char args[CLUBD_PRESS_ARGS_BYTES];
    press_ask_ready ready;
} clubd_press_seat;

typedef struct clubd_press_desk {
    const root_page_ports *ports;
    clubd_press_rules rules;
    clubd_press_seat seats[PAGESERVE_PRESS_PLACES];
    press_form_command command;
    unsigned char event[sizeof(press_asked) + CLUBD_PRESS_ARGS_BYTES];
    press_ask_desk asks;
    press_form_desk form;
} clubd_press_desk;

void clubd_press_desk_told(clubd_press_desk *desk, const clubd_press_facts *facts);
void clubd_press_desk_ports(clubd_press_desk *desk, const ports_clock_t *mono, const ports_random_t *random);
__attribute__((warn_unused_result)) const press_book *clubd_press_desk_book(const clubd_press_desk *desk);
__attribute__((warn_unused_result)) bool clubd_press_desk_on(const clubd_press_desk *desk, clubd_press_family family);
__attribute__((warn_unused_result)) bool clubd_press_desk_under_way(const clubd_press_desk *desk);
__attribute__((warn_unused_result)) bool clubd_press_desk_begin(void *context, const pageserve_press *press);
__attribute__((warn_unused_result)) pageserve_step clubd_press_desk_step(void *context, const pageserve_press_handle *handle,
                                                                          pageserve_press_answer *answer);
void clubd_press_desk_drop(void *context, const pageserve_press_handle *handle);

#endif
