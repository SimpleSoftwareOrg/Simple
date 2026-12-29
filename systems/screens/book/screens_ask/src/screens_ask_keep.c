#include <stdbool.h>
#include <stdint.h>

#include "systems/screens/book/screens_ask/src/screens_ask_part.h"

static bool find_try(screens_ask_run *run, screenbook_found *found) {
    static const args_field field = {.name = "number", .missing = "number is missing: the number of the try.",
                                     .wrong = "number is the number of the try.", .low = 1, .high = UINT32_MAX};
    uint32_t number = 0;
    if (screens_ask_count(run, &field, &number) != ARGS_GIVEN) return false;
    const screenbook_asker asker = {.person = run->call->ticket.person, .owner = true};
    if (screenbook_a_try(run->book, number, &asker, found)) return true;
    bool kept = screenbook_a_version(run->book, number, found);
    screens_ask_refuse(run, "Refused: number ");
    screens_ask_number(run, number);
    screens_ask_say(run, kept ? " was kept already. To go back to it use undo with this number." : " is no try that waits. Nothing changed.");
    return false;
}

static void describe(const screens_ask_run *run, const screens_ask_move *move, const screens_ask_stands *stands) {
    screens_ask_say(run, "The ");
    screens_ask_thing(run, &move->name);
    screens_ask_say(run, ": try ");
    screens_ask_number(run, move->held.number);
    if (stands->stored || stands->built_in) {
        screens_ask_say(run, " takes the place of ");
        screens_ask_standing(run, stands->number);
    } else {
        screens_ask_say(run, " is new");
    }
    screens_ask_say(run, ".\nEverybody who may open it sees it so at once.");
    screens_ask_reason(run, move->reason);
}

static bool press_is_there(screens_ask_run *run, const screens_ask_move *move, const screens_ask_stands *stands) {
    if (move->name.kind != SCREENBOOK_PAGE || stands->stored || stands->built_in) return true;
    if (screens_ask_doer(run) == SCREENBOOK_BY_HAND) return true;
    screens_ask_refuse(run, "Refused: a new page for the team needs an owner's own yes. An owner opens the address of the try and presses Keep. "
                            "Nothing changed.");
    return false;
}

static bool still_newest(screens_ask_run *run, const screens_ask_move *move, const screens_ask_stands *stands) {
    if (move->held.version->made_from == stands->number) return true;
    screens_ask_refuse(run, "Refused: not the newest state. This try was made from ");
    screens_ask_number(run, move->held.version->made_from);
    screens_ask_say(run, ", and meanwhile ");
    screens_ask_standing(run, stands->number);
    screens_ask_say(run, " stands. Show that, put your change into it and try again. Nothing changed.");
    return false;
}

static bool seen_is_newest(screens_ask_run *run, screens_ask_move *move, uint32_t stands) {
    static const args_field field = {.name = "seen", .missing = "confirm needs seen, the number that stood in the look before. Nothing changed.",
                                     .wrong = "seen is the number that stood in the look before.", .low = 0, .high = UINT32_MAX};
    if (screens_ask_count(run, &field, &move->seen) != ARGS_GIVEN) return false;
    if (move->seen == stands) return true;
    screens_ask_refuse(run, "Refused: not the newest state. Meanwhile ");
    screens_ask_standing(run, stands);
    screens_ask_say(run, " stands. Look again without confirm. Nothing changed.");
    return false;
}

static void settle(screens_ask_run *run, screens_ask_move *move, uint32_t stands) {
    if (!screens_ask_flag(run, "confirm")) {
        if (args_failing(&run->reader)) return;
        screens_ask_say(run, "\nNothing is changed yet. To do it, call again with confirm true and seen ");
        screens_ask_number(run, stands);
        screens_ask_say(run, ".");
        return;
    }
    if (!seen_is_newest(run, move, stands) || !screens_ask_send_kept(run, move)) return;
    screens_ask_say(run, "\nDone. It stands now. One step back: undo.");
}

void screens_ask_keep(screens_ask_run *run) {
    static const char *const names[] = {"number", "reason", "confirm", "seen"};
    screens_ask_move move = {0};
    screens_ask_known(run, names, sizeof names / sizeof names[0]);
    if (!find_try(run, &move.held)) return;
    move.name = screens_ask_name_of(&move.held);
    move.reason = screens_ask_why(run, NULL);
    if (move.reason.len == 0) move.reason = move.held.reason;
    const screens_ask_stands stands = screens_ask_stands_now(run, &move.name);
    if (!press_is_there(run, &move, &stands) || !still_newest(run, &move, &stands)) return;
    if (!screens_ask_fits(run, &move.name, move.held.text)) return;
    describe(run, &move, &stands);
    settle(run, &move, stands.number);
}

void screens_ask_drop(screens_ask_run *run) {
    static const char *const names[] = {"number"};
    screens_ask_move move = {0};
    screens_ask_known(run, names, 1);
    if (!find_try(run, &move.held)) return;
    move.name = screens_ask_name_of(&move.held);
    move.seen = move.held.number;
    if (!screens_ask_send_dropped(run, &move, SCREENBOOK_DROPPED_TRY)) return;
    screens_ask_say(run, "Try ");
    screens_ask_number(run, move.seen);
    screens_ask_say(run, " of the ");
    screens_ask_thing(run, &move.name);
    screens_ask_say(run, " is thrown away. What stands did not change.");
}
