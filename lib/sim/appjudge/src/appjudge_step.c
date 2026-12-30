#include "lib/sim/appjudge/src/appjudge_internal.h"

static bool usable(const appjudge *judge, const hostsim *sim) {
    return judge != NULL && judge->application != NULL && sim != NULL;
}

bool appjudge_begin(appjudge *judge, hostsim *sim) {
    if (!usable(judge, sim)) return false;
    judge->counting = false;
    if (!appjudge_read(judge, sim)) return false;
    judge->records = 0;
    judge->others = 0;
    judge->press_count = 0;
    judge->cut = false;
    judge->counting = true;
    return true;
}

static bool lived(int32_t code) {
    return code == HOSTSIM_RUNNING || code == HOSTSIM_NOT_QUIET || code == HOSTSIM_STUCK;
}

static int32_t settle(appjudge *judge, hostsim *sim) {
    uint64_t most_ms = (uint64_t)appjudge_most(judge, APPJUDGE_NEVER_QUIET) * APPJUDGE_SECOND_MS;
    uint64_t began = hostsim_now(sim);
    appjudge_place place = {.system = APPJUDGE_NO_SYSTEM};
    uint64_t lasted;
    int32_t code;
    do {
        code = hostsim_settle(sim);
        lasted = hostsim_now(sim) - began;
    } while (code == HOSTSIM_NOT_QUIET && lasted < most_ms);
    place.value = lasted / APPJUDGE_SECOND_MS;
    if (lived(code)) appjudge_say(judge, APPJUDGE_NEVER_QUIET, &place, code != HOSTSIM_RUNNING || lasted > most_ms);
    return code;
}

static void count_judged(appjudge *judge, appjudge_rule rule) {
    appjudge_place place = {.system = APPJUDGE_NO_SYSTEM, .value = judge->records};
    appjudge_say(judge, rule, &place, judge->records > appjudge_most(judge, rule));
}

int32_t appjudge_end(appjudge *judge, hostsim *sim) {
    int32_t code;
    bool counted;
    if (!usable(judge, sim)) return ROOT_EXIT_FAILED;
    judge->step++;
    code = settle(judge, sim);
    counted = judge->counting && appjudge_read(judge, sim);
    if (!lived(code)) judge->cut = true;
    if (counted && lived(code)) count_judged(judge, APPJUDGE_TOO_MANY_EVENTS);
    if (counted) appjudge_calls_overdue(judge, sim);
    judge->counting = false;
    return code;
}

int32_t appjudge_rest(appjudge *judge, hostsim *sim) {
    appjudge_place place = {.system = APPJUDGE_NO_SYSTEM};
    int32_t code;
    if (!usable(judge, sim) || !appjudge_begin(judge, sim)) return ROOT_EXIT_FAILED;
    judge->step++;
    code = hostsim_run_for(sim, APPJUDGE_REST_MS);
    if (code == HOSTSIM_STUCK) appjudge_say(judge, APPJUDGE_NEVER_QUIET, &place, true);
    if (appjudge_read(judge, sim) && code == HOSTSIM_RUNNING) {
        count_judged(judge, APPJUDGE_BUSY_AT_REST);
        appjudge_calls_overdue(judge, sim);
    }
    judge->counting = false;
    return code;
}

uint32_t appjudge_press_count(const appjudge *judge) {
    return judge == NULL ? 0 : judge->press_count;
}

const appjudge_press *appjudge_press_at(const appjudge *judge, uint32_t index) {
    return index < appjudge_press_count(judge) ? &judge->presses[index] : NULL;
}

static bool seen_in_step(const appjudge *judge, const appjudge_press *press) {
    for (uint32_t index = 0; index < judge->press_count; index++) {
        if (judge->presses[index].seq == press->seq && judge->presses[index].system == press->system) return true;
    }
    return false;
}

bool appjudge_pressed(appjudge *judge, const appjudge_press *press, core_str_t lines) {
    appjudge_place place = {.what = "press"};
    if (judge == NULL || judge->application == NULL || press == NULL) return false;
    if (judge->counting || judge->cut || !seen_in_step(judge, press)) {
        appjudge_pass_over(judge, APPJUDGE_NO_END, NULL);
        return false;
    }
    place.seq = press->seq;
    place.system = press->system;
    appjudge_say(judge, APPJUDGE_NO_END, &place, judge->others == 0 && lines.len == 0);
    return true;
}
