#ifndef APPS_CLUB_CLUBD_PRESS_ASK_PRESS_ASK_DESK_H
#define APPS_CLUB_CLUBD_PRESS_ASK_PRESS_ASK_DESK_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/press_ask/press_ask.h"
#include "systems/posting/editorial/posting_view/posting_view_question.h"

enum { PRESS_ASK_LINE_BYTES = POSTING_VIEW_SHOW_MAX + 128 };

typedef struct press_ask_sheet {
    posting_view_scratch *room;
    posting_view_question_post question;
    posting_content_approval found;
    char line[PRESS_ASK_LINE_BYTES];
} press_ask_sheet;

typedef struct press_ask_desk {
    screenasks_book book;
    posting_view_scratch view_room;
    press_ask_sheet sheet;
    screenasks_question pending;
    screenasks_number last;
    ports_clock_t mono;
    ports_random_t random;
    bool has_mono;
    bool has_random;
    uint8_t reserved[6];
} press_ask_desk;

void press_ask_desk_clear(press_ask_desk *desk);
void press_ask_desk_ports(press_ask_desk *desk, const ports_clock_t *mono, const ports_random_t *random);
__attribute__((warn_unused_result)) bool press_ask_desk_open_one(press_ask_desk *desk, press_ask_number *opened);
__attribute__((warn_unused_result)) press_ask_tap_status press_ask_desk_tap(press_ask_desk *desk, press_ask_tap_ask *ask);
__attribute__((warn_unused_result)) screenasks_answer press_ask_desk_yes(press_ask_desk *desk, const pageserve_press *press, press_ask_yes_out *out);
__attribute__((warn_unused_result)) screenasks_answer press_ask_desk_no(press_ask_desk *desk, const pageserve_press *press);

#endif
