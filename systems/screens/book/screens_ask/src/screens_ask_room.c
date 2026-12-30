#include <stdbool.h>
#include <stdint.h>

#include "systems/screens/book/screens_ask/src/screens_ask_part.h"

enum { NAMED = 5 };

static void put_waiting(const screens_ask_run *run, const screenbook_found *found) {
    const screenbook_name name = screens_ask_name_of(found);
    screens_ask_say(run, "\n");
    screens_ask_number(run, found->number);
    screens_ask_say(run, found->version->kept ? " | an earlier version of the " : " | a try of the ");
    screens_ask_thing(run, &name);
    screens_ask_say(run, " | ");
    screens_ask_day(run, found->version->when_us);
    screens_ask_say(run, " | ");
    screens_ask_number(run, found->text.len);
    screens_ask_say(run, " bytes");
}

void screens_ask_store(const screens_ask_run *run) {
    screens_ask_number(run, run->book->store_used);
    screens_ask_say(run, " of ");
    screens_ask_number(run, SCREENBOOK_STORE_BYTES);
    screens_ask_say(run, " bytes");
}

bool screens_ask_has_room(screens_ask_run *run, uint32_t text_bytes) {
    uint32_t number = 0;
    if (screenbook_try_has_room(run->book, text_bytes)) return true;
    screens_ask_refuse(run, "Refused: the store of the screens is full, ");
    screens_ask_store(run);
    screens_ask_say(run, ". Nothing was stored, and nothing is thrown away by itself. Drop what nobody needs any more, by its number, and try "
                         "again. The oldest that do not stand:");
    for (uint32_t row = 0; row < NAMED; row++) {
        screenbook_found found;
        number = screenbook_oldest_in_wait(run->book, number);
        if (!screenbook_a_version(run->book, number, &found)) break;
        put_waiting(run, &found);
    }
    return false;
}

bool screens_ask_may_open(screens_ask_run *run, const screenbook_name *name) {
    if (screenbook_may_open(run->book, name)) return true;
    screens_ask_refuse(run, "Refused: 128 pages and blocks are stored already, the most there may be. Take one away with undo and number 0, drop its "
                            "versions, and try again. Nothing changed.");
    return false;
}

void screens_ask_leaving(const screens_ask_run *run) {
    screenbook_found found;
    if (!screenbook_a_version(run->book, screenbook_try_that_leaves(run->book), &found)) return;
    const screenbook_name name = screens_ask_name_of(&found);
    screens_ask_say(run, "\n32 tries wait, the most there may be, so the oldest had to leave: try ");
    screens_ask_number(run, found.number);
    screens_ask_say(run, " of the ");
    screens_ask_thing(run, &name);
    screens_ask_say(run, ".");
}

static bool find_leaving(screens_ask_run *run, screens_ask_move *move) {
    static const args_field field = {.name = "number", .missing = "number is missing: the number of a try or of an earlier version.",
                                     .wrong = "number is the number of a try or of an earlier version.", .low = 1, .high = UINT32_MAX};
    if (screens_ask_count(run, &field, &move->seen) != ARGS_GIVEN) return false;
    if (!screenbook_a_version(run->book, move->seen, &move->held)) {
        screens_ask_refuse(run, "Not found: there is no such number here any more. Nothing changed.");
        return false;
    }
    move->name = screens_ask_name_of(&move->held);
    if (screens_ask_stands_now(run, &move->name).number != move->seen) return true;
    screens_ask_refuse(run, "Refused: ");
    screens_ask_standing(run, move->seen);
    screens_ask_say(run, " stands now. Go back with undo first. Nothing changed.");
    return false;
}

void screens_ask_drop(screens_ask_run *run) {
    static const char *const names[] = {"number"};
    screens_ask_move move = {0};
    screens_ask_known(run, names, 1);
    if (!find_leaving(run, &move)) return;
    bool kept = move.held.version->kept;
    if (!screens_ask_send_dropped(run, &move, kept ? SCREENBOOK_DROPPED_EARLIER : SCREENBOOK_DROPPED_TRY)) return;
    screens_ask_say(run, kept ? "The earlier version " : "Try ");
    screens_ask_number(run, move.seen);
    screens_ask_say(run, " of the ");
    screens_ask_thing(run, &move.name);
    screens_ask_say(run, kept ? " is thrown away; undo cannot go back to it any more. What stands did not change."
                              : " is thrown away. What stands did not change.");
}
