#include <string.h>

#include "lib/sim/appjudge/src/appjudge_internal.h"

static const char CALL[] = "call";

static bool usable(const appjudge *judge) {
    return judge != NULL && judge->application != NULL;
}

void appjudge_rounds(appjudge *judge, core_str_t screen) {
    if (!usable(judge)) return;
    if (judge->round.open && judge->round.count > 0) appjudge_pass_over(judge, APPJUDGE_GROWS, NULL);
    judge->round = (appjudge_rounding){.bytes = screen.len, .open = true};
}

bool appjudge_round(appjudge *judge, core_str_t screen) {
    appjudge_place place = {.system = APPJUDGE_NO_SYSTEM};
    appjudge_rounding *round;
    if (!usable(judge) || !judge->round.open) return false;
    round = &judge->round;
    if (screen.len > round->bytes) round->longer++;
    round->bytes = screen.len;
    round->count++;
    if (round->count < appjudge_most(judge, APPJUDGE_GROWS)) return true;
    place.value = round->longer;
    appjudge_say(judge, APPJUDGE_GROWS, &place, round->longer == round->count);
    round->open = false;
    return true;
}

bool appjudge_visit(appjudge *judge, hostsim *sim) {
    if (!usable(judge) || sim == NULL) return false;
    judge->visiting = appjudge_read(judge, sim);
    judge->note.held = judge->visiting && judge->note.held && judge->note.started;
    appjudge_states_look(judge);
    appjudge_states_note(judge);
    return judge->visiting;
}

bool appjudge_screen(appjudge *judge, hostsim *sim, core_str_t screen) {
    if (!usable(judge) || sim == NULL) return false;
    judge->note.held = false;
    if (screen.len == 0 || !appjudge_read(judge, sim) || !judge->visiting) return false;
    judge->visiting = false;
    judge->note = (appjudge_note){.digest = appjudge_digest(screen.ptr, screen.len), .bytes = screen.len,
                                  .lost = {.system = APPJUDGE_NO_SYSTEM}, .held = true};
    appjudge_states_look(judge);
    appjudge_states_note(judge);
    return true;
}

static const char *excuse(const appjudge_note *note) {
    if (note->lost.what != NULL) return NULL;
    return note->why == NULL && note->calls_open ? CALL : note->why;
}

bool appjudge_back(appjudge *judge, hostsim *sim, core_str_t screen) {
    appjudge_note *note;
    const char *why;
    bool same;
    if (!usable(judge) || sim == NULL || !appjudge_read(judge, sim)) return false;
    note = &judge->note;
    if (!note->held || !note->started) return false;
    note->held = false;
    judge->visiting = false;
    same = note->bytes == screen.len && note->digest == appjudge_digest(screen.ptr, screen.len);
    appjudge_states_look(judge);
    why = same ? NULL : excuse(note);
    if (why != NULL) {
        appjudge_pass_over(judge, APPJUDGE_OTHER_AFTER_RESTART, why);
        return false;
    }
    note->lost.value = screen.len;
    appjudge_say(judge, APPJUDGE_OTHER_AFTER_RESTART, &note->lost, !same);
    return true;
}
