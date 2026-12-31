#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/press/catalog/press_catalog.h"
#include "systems/screens/book/screens_ask/src/screens_ask_part.h"
#include "lib/view/screendiff/book/screendiff_book.h"

static const uint64_t PRINT_START = UINT64_C(14695981039346656037);
static const uint64_t PRINT_TIMES = UINT64_C(1099511628211);

uint64_t screens_ask_print(core_str_t text) {
    uint64_t print = PRINT_START;
    for (size_t place = 0; place < text.len; place++) {
        unsigned char byte = 0;
        memcpy(&byte, text.ptr + place, 1);
        print = (print ^ byte) * PRINT_TIMES;
    }
    return print;
}

screens_ask_stands screens_ask_stands_now(const screens_ask_run *run, const screenbook_name *name) {
    screens_ask_stands stands = {0};
    screenbook_found found;
    stands.built_in = screens_of_the_club.standard(name->kind, name->name, &stands.text);
    if (stands.built_in) stands.standard = screens_ask_print(stands.text);
    if (!screenbook_now(run->book, name, &found)) return stands;
    stands.stored = true;
    stands.number = found.number;
    stands.text = found.text;
    return stands;
}

uint8_t screens_ask_doer(const screens_ask_run *run) {
    return run->call->ticket.conn >> PRESS_CONN_MARK_BIT == PRESS_CONN_MARK ? SCREENBOOK_BY_HAND : SCREENBOOK_BY_AGENT;
}

screenbook_name screens_ask_name_of(const screenbook_found *found) {
    return (screenbook_name){.name = found->name, .whose = found->version->whose, .kind = found->version->kind};
}

bool screens_ask_fits(screens_ask_run *run, const screenbook_name *name, core_str_t text) {
    const screens_change change = {.room = run->scratch->club, .room_bytes = sizeof run->scratch->club,
                                   .book = run->book, .name = name->name, .text = text, .kind = name->kind};
    core_buf_truncate(&run->why, 0);
    if (screens_of_the_club.check(&change, &run->why)) return true;
    screens_ask_refuse(run, "Refused: the document of the ");
    screens_ask_thing(run, name);
    screens_ask_say(run, " does not fit this program. Nothing changed.\n");
    screens_ask_put(run, core_buf_str(&run->why));
    return false;
}

void screens_ask_changes(const screens_ask_run *run, const screens_ask_stands *stands, uint8_t kind, core_str_t text) {
    const screendiff_book_ask ask = {.book = run->book, .rules = screens_of_the_club.rules, .standard = screens_of_the_club.standard,
                                     .before = stands->text, .after = text, .kind = kind};
    core_arena_t arena;
    CORE_ARENA_START(&arena, run->scratch->club);
    const screendiff *found = screendiff_book_read(&ask, &arena);
    screens_ask_say(run, found == NULL ? "\nWhat changes could not be worked out." : "\nWhat changes against what stands now:");
    if (found != NULL) screendiff_tell(found, run->text);
}

bool screens_ask_goes_back(screens_ask_run *run, const screenbook_name *name, core_str_t text) {
    const screens_change change = {.room = run->scratch->club, .room_bytes = sizeof run->scratch->club,
                                   .book = run->book, .name = name->name, .text = text, .kind = name->kind, .back = true};
    core_buf_truncate(&run->why, 0);
    if (screens_of_the_club.check(&change, &run->why)) return true;
    screens_ask_refuse(run, "Refused: the ");
    screens_ask_thing(run, name);
    screens_ask_say(run, text.len == 0 ? " cannot be taken away now. Nothing changed.\n" : " cannot go back to this number now. Nothing changed.\n");
    screens_ask_put(run, core_buf_str(&run->why));
    return false;
}

static void put_tail(unsigned char *tail, const screens_ask_move *move, core_str_t text) {
    memcpy(tail, move->name.name.ptr, move->name.name.len);
    tail += move->name.name.len;
    if (move->reason.len != 0) memcpy(tail, move->reason.ptr, move->reason.len);
    if (text.len != 0) memcpy(tail + move->reason.len, text.ptr, text.len);
}

bool screens_ask_send_kept(screens_ask_run *run, const screens_ask_move *move) {
    const screenbook_version *version = move->held.version;
    const screenbook_kept event = {.standard = screens_ask_stands_now(run, &move->name).standard, .number = move->held.number,
                                   .seen = move->seen, .made_from = version->made_from, .whose = move->name.whose,
                                   .person = run->call->ticket.person, .kind = move->name.kind, .doer = screens_ask_doer(run),
                                   .how = version->kept ? SCREENBOOK_KEPT_AGAIN : SCREENBOOK_KEPT_TRY,
                                   .name_bytes = core_at_most_u16(move->name.name.len, SCREENBOOK_NAME_BYTES),
                                   .reason_bytes = core_at_most_u16(move->reason.len, SCREENBOOK_REASON_BYTES),
                                   .text_bytes = core_at_most_u16(move->held.text.len, SCREENBOOK_TEXT_BYTES)};
    uint32_t bytes = (uint32_t)event.name_bytes + event.reason_bytes + event.text_bytes;
    unsigned char *tail = screens_ask_emit_kept(run->out, &event, bytes);
    if (tail == NULL) {
        screens_ask_refuse(run, "Failed: there is no room to write this now. Nothing changed.");
        return false;
    }
    put_tail(tail, move, move->held.text);
    ev_commit(run->out);
    return true;
}

bool screens_ask_send_dropped(screens_ask_run *run, const screens_ask_move *move, uint8_t what) {
    const screenbook_dropped event = {.number = move->seen, .whose = move->name.whose, .person = run->call->ticket.person,
                                      .kind = move->name.kind, .doer = screens_ask_doer(run), .what = what,
                                      .name_bytes = core_at_most_u16(move->name.name.len, SCREENBOOK_NAME_BYTES),
                                      .reason_bytes = core_at_most_u16(move->reason.len, SCREENBOOK_REASON_BYTES)};
    unsigned char *tail = screens_ask_emit_dropped(run->out, &event, (uint32_t)event.name_bytes + event.reason_bytes);
    if (tail == NULL) {
        screens_ask_refuse(run, "Failed: there is no room to write this now. Nothing changed.");
        return false;
    }
    put_tail(tail, move, (core_str_t){0});
    ev_commit(run->out);
    return true;
}
