#include <string.h>

#include "lib/sim/appjudge/src/appjudge_internal.h"

int32_t appjudge_stop(appjudge *judge, hostsim *sim) {
    if (judge == NULL || judge->application == NULL || sim == NULL) return ROOT_EXIT_FAILED;
    judge->digested = hostsim_running(sim) && appjudge_read(judge, sim);
    if (judge->digested) {
        appjudge_states_keep(judge->application, judge->digests);
        judge->digest_at = judge->offset;
    }
    return hostsim_stop(sim);
}

static bool told_nothing(evreplay_rc result) {
    switch (result) {
        case EVREPLAY_ARG:
        case EVREPLAY_MEMORY:
        case EVREPLAY_WIRING:
        case EVREPLAY_MISSING:
        case EVREPLAY_POISONED:
        case EVREPLAY_IO: return true;
        default: return false;
    }
}

static void states_judged(appjudge *judge) {
    appjudge_place place = {.system = APPJUDGE_NO_SYSTEM};
    bool differs = judge->digested && judge->digest_at == judge->offset &&
                   appjudge_states_differ(judge->application, judge->digests, &place);
    appjudge_say(judge, APPJUDGE_OTHER_REPLAY, &place, differs);
}

bool appjudge_replay(appjudge *judge, hostsim *sim) {
    evreplay_report report;
    evreplay_rc result;
    if (judge == NULL || judge->application == NULL || sim == NULL || hostsim_running(sim)) return false;
    memset(&report, 0, sizeof report);
    result = appjudge_read(judge, sim) ? hostsim_replay(sim, &report) : EVREPLAY_IO;
    if (told_nothing(result)) {
        appjudge_pass_over(judge, APPJUDGE_OTHER_REPLAY, NULL);
        return false;
    }
    if (result == EVREPLAY_SAME) {
        states_judged(judge);
    } else {
        appjudge_place place = {.seq = report.step_seq, .value = result, .what = "record", .system = report.system};
        appjudge_say(judge, APPJUDGE_OTHER_REPLAY, &place, true);
    }
    return true;
}
