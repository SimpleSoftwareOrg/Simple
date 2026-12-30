#include <stdbool.h>
#include <stdint.h>

#include "systems/screens/book/screens_ask/src/screens_ask_part.h"

typedef struct undo_ask {
    screens_ask_move move;
    screens_ask_stands stands;
    uint32_t target;
    uint8_t reserved[4];
} undo_ask;

static bool ever_kept(const screens_ask_run *run, const undo_ask *ask) {
    return screenbook_document_of(run->book, &ask->move.name) != NULL;
}

static bool find_target(screens_ask_run *run, undo_ask *ask) {
    static const args_field field = {.name = "number", .wrong = "number is a number of the history, or 0 for the one in the program.",
                                     .low = 0, .high = UINT32_MAX};
    args_rc got = screens_ask_count(run, &field, &ask->target);
    if (got == ARGS_FAILED) return false;
    if (got == ARGS_ABSENT) ask->target = screenbook_before(run->book, &ask->move.name);
    if (ever_kept(run, ask) && ask->target != ask->stands.number) return true;
    screens_ask_refuse(run, "Refused: there is nothing to go back to; ");
    screens_ask_standing(run, ask->stands.number);
    screens_ask_say(run, " stands. Nothing changed.");
    return false;
}

static bool seen_holds(screens_ask_run *run, const undo_ask *ask) {
    static const args_field field = {.name = "seen", .wrong = "seen is the number that stood when you looked.", .low = 0, .high = UINT32_MAX};
    uint32_t seen = 0;
    args_rc got = screens_ask_count(run, &field, &seen);
    if (got != ARGS_GIVEN || seen == ask->stands.number) return got != ARGS_FAILED;
    screens_ask_refuse(run, "Refused: not the newest state. Meanwhile ");
    screens_ask_standing(run, ask->stands.number);
    screens_ask_say(run, " stands. Nothing changed.");
    return false;
}

static bool go_to_version(screens_ask_run *run, undo_ask *ask) {
    screens_ask_move *move = &ask->move;
    bool held = screenbook_a_version(run->book, ask->target, &move->held) && move->held.version->kept;
    if (held) {
        const screenbook_name name = screens_ask_name_of(&move->held);
        held = name.kind == move->name.kind && core_str_eq(name.name, move->name.name);
    }
    if (!held) {
        screens_ask_refuse(run, "Refused: number ");
        screens_ask_number(run, ask->target);
        screens_ask_say(run, " is no kept version of this one that is still here. See history. Nothing changed.");
        return false;
    }
    return screens_ask_goes_back(run, &move->name, move->held.text) && screens_ask_send_kept(run, move);
}

static bool go_back(screens_ask_run *run, undo_ask *ask) {
    if (ask->target != 0) return go_to_version(run, ask);
    return screens_ask_goes_back(run, &ask->move.name, (core_str_t){0}) && screens_ask_send_dropped(run, &ask->move, SCREENBOOK_DROPPED_STORED);
}

static void tell(const screens_ask_run *run, const undo_ask *ask) {
    bool gone = ask->target == 0 && !ask->stands.built_in;
    screens_ask_say(run, "Done. The ");
    screens_ask_thing(run, &ask->move.name);
    if (gone) {
        screens_ask_say(run, " is taken away: it is not in the program, so nothing stands now");
    } else {
        screens_ask_say(run, " is again ");
        screens_ask_standing(run, ask->target);
    }
    screens_ask_say(run, core_buf_len(&run->why) > 0 ? ". " : ".");
    screens_ask_put(run, core_buf_str(&run->why));
    if (ask->stands.number == 0) return;
    screens_ask_say(run, "\nForward again: undo with number ");
    screens_ask_number(run, ask->stands.number);
    screens_ask_say(run, ".");
}

void screens_ask_undo(screens_ask_run *run) {
    static const char *const names[] = {"kind", "name", "number", "reason", "seen"};
    undo_ask ask = {0};
    screens_ask_known(run, names, sizeof names / sizeof names[0]);
    if (!screens_ask_name(run, &ask.move.name)) return;
    ask.move.reason = screens_ask_why(run, NULL);
    ask.stands = screens_ask_stands_now(run, &ask.move.name);
    ask.move.seen = ask.stands.number;
    if (find_target(run, &ask) && seen_holds(run, &ask) && go_back(run, &ask)) tell(run, &ask);
}
