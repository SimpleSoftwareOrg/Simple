#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/hostsim/tests/storm.h"
#include "lib/sim/testfit/testfit.h"

enum { TURNS_PER_SECOND = 8, TURNS_SPARE = 1000, BETWEEN_TICKS_MS = 500, SECOND_MS = 1000 };

static const char KEYS_PATH[] = "/cdn-cgi/access/certs";

storm_starts storm_log;

uint64_t storm_seconds(void) {
    int64_t wall_ms = hostsim_wall_ms(&fix_sim);
    return wall_ms <= 0 ? 0 : (uint64_t)wall_ms / SECOND_MS;
}

static uint64_t lag_of(const signin_pace *pace) {
    return pace->reason != SIGNIN_SCHEDULE && pace->reason != SIGNIN_MANUAL ? 1u : 0u;
}

static uint64_t age_of(const signin_pace *pace) {
    uint64_t now = storm_seconds();
    uint64_t from = (uint64_t)pace->start_s + lag_of(pace);
    uint64_t timed = pace->start_s != 0 && now > from ? now - from : 0;
    return timed > pace->start_age_s ? timed : pace->start_age_s;
}

uint64_t storm_start_age(void) {
    const signin_pace *pace = fix_pace();
    return pace == NULL ? UINT64_MAX : age_of(pace);
}

static void note_end(const signin_pace *pace) {
    uint64_t ended = pace->failures == 0 ? pace->ok_s : storm_seconds();
    if (pace->fetches == storm_log.fetches) return;
    storm_log.fetches = pace->fetches;
    if (storm_log.ends < STORM_STARTS) storm_log.ended[storm_log.ends] = ended;
    storm_log.ends++;
}

void storm_note(void) {
    const signin_pace *pace = fix_pace();
    if (pace != NULL) note_end(pace);
    if (pace == NULL || pace->last_call == storm_log.seen) return;
    storm_log.seen = pace->last_call;
    if (storm_log.count < STORM_STARTS) storm_log.seconds[storm_log.count] = pace->start_s;
    storm_log.count++;
}

bool storm_serving(void) {
    memset(&storm_log, 0, sizeof storm_log);
    if (fix_start() != HOSTSIM_RUNNING) return false;
    storm_note();
    return true;
}

uint32_t storm_failing(uint16_t status, uint32_t retry_after_s, uint32_t times) {
    hostsim_answer answer = {.host = hostsim_issuer_host(), .path = core_str_from_cstr(KEYS_PATH), .status = status,
                             .outcome = HTTPS_ANSWERED, .exchanged = 1, .retry_after_s = retry_after_s,
                             .times = times};
    return hostsim_rule_add(&fix_sim, &answer);
}

static uint64_t mono_at(uint64_t wall_ms) {
    int64_t now_wall = hostsim_wall_ms(&fix_sim);
    uint64_t now = hostsim_now(&fix_sim);
    return now_wall >= 0 && wall_ms > (uint64_t)now_wall ? now + (wall_ms - (uint64_t)now_wall) : now;
}

static void post_calls(const storm_calls *calls) {
    if (calls == NULL) return;
    for (uint32_t index = 0; index < calls->count; index++) {
        uint64_t second = storm_log.seconds[0] + calls->first_s + calls->every_s * index;
        testfit_sure(fix_call(mono_at(second * SECOND_MS + BETWEEN_TICKS_MS), calls->token) != 0);
    }
}

bool storm_run(uint64_t seconds, const storm_calls *calls) {
    uint64_t from = storm_seconds();
    uint64_t turns = seconds * TURNS_PER_SECOND + TURNS_SPARE;
    post_calls(calls);
    while (storm_seconds() - from < seconds) {
        if (turns == 0 || hostsim_turn(&fix_sim) != HOSTSIM_RUNNING) return false;
        turns--;
        storm_note();
    }
    return true;
}

bool storm_turn_to_age(uint32_t age_s) {
    const signin_pace *pace = fix_pace();
    uint64_t target;
    if (pace == NULL) return false;
    target = ((uint64_t)pace->start_s + lag_of(pace) + age_s) * SECOND_MS;
    if (hostsim_settle_until(&fix_sim, mono_at(target)) != HOSTSIM_RUNNING) return false;
    storm_note();
    hostsim_advance(&fix_sim, mono_at(target) - hostsim_now(&fix_sim));
    return storm_start_age() == age_s;
}

uint64_t storm_gap(uint32_t index) {
    if (index == 0 || index >= storm_log.count || index >= STORM_STARTS) return 0;
    return storm_log.seconds[index] - storm_log.seconds[index - 1u];
}
