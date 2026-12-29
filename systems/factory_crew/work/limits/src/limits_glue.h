#ifndef SYSTEMS_FACTORY_CREW_WORK_LIMITS_SRC_LIMITS_GLUE_H
#define SYSTEMS_FACTORY_CREW_WORK_LIMITS_SRC_LIMITS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_crew/work/catalog/crew_work_catalog.h"
#include "systems/factory_crew/work/limits/limits.h"

enum { LIMITS_WALL_MS = 300000, LIMITS_GRACE_MS = 5000, LIMITS_TABLE_MOST = 65536 };

enum { LIMITS_SAME_RESET_S = 3600, LIMITS_HOURS_MOST_S = 21600, LIMITS_WEEK_MOST_S = 691200 };

static const int64_t LIMITS_SECOND_US = 1000000;

typedef struct limits_turn {
    const limits_book *before;
    limits_book *after;
    const ev_head *head;
    ev_out *out;
    uint32_t sent;
} limits_turn;

typedef struct limits_name {
    uint8_t vendor;
    uint8_t window;
    uint8_t group;
} limits_name;

typedef struct limits_line {
    core_str_t account;
    core_str_t window;
    crew_limit_seen seen;
} limits_line;

__attribute__((warn_unused_result)) bool limits_is_whole(core_str_t table);
__attribute__((warn_unused_result)) bool limits_next_line(core_str_t *rest, limits_line *line);
__attribute__((warn_unused_result)) bool limits_name_of(uint8_t vendor, core_str_t text, limits_name *name);
__attribute__((warn_unused_result)) bool limits_has_whole(uint8_t vendor);

__attribute__((warn_unused_result)) uint32_t limits_place(const limits_account *account, uint8_t window, uint8_t group);
__attribute__((warn_unused_result)) bool limits_is_empty_row(const limits_row *row, int64_t now_us);
__attribute__((warn_unused_result)) bool limits_is_due(const limits_book *book, int64_t now_us);
__attribute__((warn_unused_result)) bool limits_held_ends(const limits_held *held, int64_t now_us);

void limits_take_table(limits_turn *turn, core_str_t table);
void limits_take_refusal(limits_turn *turn, const crew_seat_ended *event);
void limits_say(const limits_turn *turn);

__attribute__((warn_unused_result)) const limits_book *limits_read_book(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *limits_emit_wanted(ev_out *out, const proc_start_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool limits_emit_seen(ev_out *out, const crew_limit_seen *event);
__attribute__((warn_unused_result)) bool limits_emit_pace(ev_out *out, const crew_pace_changed *event);
__attribute__((warn_unused_result)) bool limits_emit_held(ev_out *out, const crew_reset_held *event);
__attribute__((warn_unused_result)) bool limits_emit_answered(ev_out *out, const crew_answered *event);
__attribute__((warn_unused_result)) bool limits_emit_kill(ev_out *out, const proc_kill_wanted *event);

void limits_on_asked(const ev_view *view, const ev_head *head, const crew_asked *event, ev_out *out);
void limits_on_seat_ended(const ev_view *view, const ev_head *head, const crew_seat_ended *event, ev_out *out);
void limits_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out);
void limits_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void limits_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void limits_book_on_added(limits_book *book, const ev_head *head, const crew_account_added *event);
void limits_book_on_changed(limits_book *book, const ev_head *head, const crew_account_changed *event);
void limits_book_on_seen(limits_book *book, const ev_head *head, const crew_limit_seen *event);
void limits_book_on_pace(limits_book *book, const ev_head *head, const crew_pace_changed *event);
void limits_book_on_held(limits_book *book, const ev_head *head, const crew_reset_held *event);
void limits_book_on_wanted(limits_book *book, const ev_head *head, const proc_start_wanted *event);
void limits_book_on_stored(limits_book *book, const ev_head *head, const proc_output_stored *event);
void limits_book_on_killed(limits_book *book, const ev_head *head, const proc_kill_wanted *event);
void limits_book_on_tick(limits_book *book, const ev_head *head, const clock_tick *event);
void limits_book_on_wake(limits_book *book, const ev_head *head, const clock_wake *event);
void limits_book_on_started(limits_book *book, const ev_head *head, const ev_started *event);

#endif
