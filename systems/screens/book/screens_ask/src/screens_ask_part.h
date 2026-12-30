#ifndef SYSTEMS_SCREENS_BOOK_SCREENS_ASK_SRC_SCREENS_ASK_PART_H
#define SYSTEMS_SCREENS_BOOK_SCREENS_ASK_SRC_SCREENS_ASK_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/args/args.h"
#include "systems/screens/book/catalog/screens_catalog.h"
#include "systems/screens/book/screens_ask/screens_ask.h"
#include "systems/screens/book/screens_ask/screens_club.h"
#include "systems/screens/book/screens_people/screens_people.h"

typedef struct screens_ask_run {
    const call_request *call;
    const screenbook_book *book;
    const screens_people_book *people;
    screens_ask_scratch *scratch;
    core_buf_t *text;
    ev_out *out;
    core_arena_t arena;
    args_reader reader;
    core_buf_t why;
    int64_t now_us;
} screens_ask_run;

typedef struct screens_ask_stands {
    core_str_t text;
    uint64_t standard;
    uint32_t number;
    bool stored;
    bool built_in;
    uint8_t reserved[2];
} screens_ask_stands;

typedef struct screens_ask_move {
    screenbook_name name;
    screenbook_found held;
    core_str_t reason;
    uint32_t seen;
    uint8_t reserved[4];
} screens_ask_move;

__attribute__((warn_unused_result)) unsigned char *screens_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *screens_ask_emit_tried(ev_out *out, const screenbook_tried *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *screens_ask_emit_kept(ev_out *out, const screenbook_kept *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *screens_ask_emit_dropped(ev_out *out, const screenbook_dropped *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) const screens_people_book *screens_ask_read_people(const ev_view *view);
__attribute__((warn_unused_result)) const screenbook_book *screens_ask_read_book(const ev_view *view);
void screens_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void screens_ask_list(screens_ask_run *run);
void screens_ask_show(screens_ask_run *run);
void screens_ask_guide(screens_ask_run *run);
void screens_ask_try(screens_ask_run *run);
void screens_ask_keep(screens_ask_run *run);
void screens_ask_undo(screens_ask_run *run);
void screens_ask_history(screens_ask_run *run);
void screens_ask_drop(screens_ask_run *run);
void screens_ask_guide_reads(const screens_ask_run *run);
void screens_ask_guide_read(screens_ask_run *run, core_str_t name);
void screens_ask_guide_actions(const screens_ask_run *run);

void screens_ask_say(const screens_ask_run *run, const char *words);
void screens_ask_put(const screens_ask_run *run, core_str_t words);
void screens_ask_number(const screens_ask_run *run, uint64_t number);
void screens_ask_refuse(screens_ask_run *run, const char *words);
void screens_ask_person(const screens_ask_run *run, uint32_t person, uint8_t doer);
void screens_ask_day(const screens_ask_run *run, int64_t when_us);
void screens_ask_thing(const screens_ask_run *run, const screenbook_name *name);
__attribute__((warn_unused_result)) bool screens_ask_goes_on(core_str_t text, size_t place);
void screens_ask_reason(const screens_ask_run *run, core_str_t reason);
void screens_ask_one_line(const screens_ask_run *run, core_str_t reason, size_t most);
void screens_ask_address(const screens_ask_run *run, const screens_look *look);
void screens_ask_standing(const screens_ask_run *run, uint32_t number);
void screens_ask_changes(const screens_ask_run *run, const screens_ask_stands *stands, uint8_t kind, core_str_t text);

void screens_ask_known(screens_ask_run *run, const char *const *names, uint8_t count);
__attribute__((warn_unused_result)) bool screens_ask_kind(screens_ask_run *run, bool needed, uint8_t *kind);
__attribute__((warn_unused_result)) bool screens_ask_name(screens_ask_run *run, screenbook_name *name);
__attribute__((warn_unused_result)) args_rc screens_ask_count(screens_ask_run *run, const args_field *field, uint32_t *count);
__attribute__((warn_unused_result)) bool screens_ask_flag(screens_ask_run *run, const char *name);
__attribute__((warn_unused_result)) core_str_t screens_ask_why(screens_ask_run *run, const char *missing);

void screens_ask_store(const screens_ask_run *run);
void screens_ask_leaving(const screens_ask_run *run);
__attribute__((warn_unused_result)) bool screens_ask_has_room(screens_ask_run *run, uint32_t text_bytes);
__attribute__((warn_unused_result)) bool screens_ask_may_open(screens_ask_run *run, const screenbook_name *name);

__attribute__((warn_unused_result)) uint64_t screens_ask_print(core_str_t text);
__attribute__((warn_unused_result)) screens_ask_stands screens_ask_stands_now(const screens_ask_run *run, const screenbook_name *name);
__attribute__((warn_unused_result)) uint8_t screens_ask_doer(const screens_ask_run *run);
__attribute__((warn_unused_result)) screenbook_name screens_ask_name_of(const screenbook_found *found);
__attribute__((warn_unused_result)) bool screens_ask_fits(screens_ask_run *run, const screenbook_name *name, core_str_t text);
__attribute__((warn_unused_result)) bool screens_ask_goes_back(screens_ask_run *run, const screenbook_name *name, core_str_t text);
__attribute__((warn_unused_result)) bool screens_ask_send_kept(screens_ask_run *run, const screens_ask_move *move);
__attribute__((warn_unused_result)) bool screens_ask_send_dropped(screens_ask_run *run, const screens_ask_move *move, uint8_t what);

#endif
