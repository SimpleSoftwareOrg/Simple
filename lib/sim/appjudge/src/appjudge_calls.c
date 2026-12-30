#include <string.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/sim/appjudge/src/appjudge_internal.h"

static const char WHAT[] = "call";

static bool same_place(const appjudge_call *open, const rawfile_record *record) {
    return open->system + 1u == record->system && open->scope == record->head.kind / EV_SCOPE_KINDS;
}

static uint64_t late_by(const appjudge_call *open, int64_t time_us) {
    uint64_t due_us = open->due_us & INT64_MAX;
    uint64_t now_us = time_us & INT64_MAX;
    return time_us > open->due_us ? now_us - due_us : 0;
}

static uint64_t most_late(const appjudge *judge) {
    return (uint64_t)appjudge_most(judge, APPJUDGE_NO_END) * APPJUDGE_SECOND_US;
}

static void call_ended(appjudge *judge, uint32_t index, int64_t time_us) {
    appjudge_call *open = &judge->calls[index];
    uint64_t late_us = late_by(open, time_us);
    appjudge_place place = {.seq = open->seq, .system = open->system, .value = late_us / APPJUDGE_SECOND_US,
                            .what = WHAT};
    judge->call_count--;
    memmove(open, open + 1, (judge->call_count - index) * sizeof *open);
    appjudge_say(judge, APPJUDGE_NO_END, &place, late_us > most_late(judge));
}

static int64_t due_of(const outcall_go *sent, int64_t time_us) {
    int64_t due_us = sent->deadline_us > time_us ? sent->deadline_us : time_us;
    return due_us > 0 ? due_us : 0;
}

static void go_see(appjudge *judge, const rawfile_record *record) {
    appjudge_call *open;
    outcall_go sent;
    if (record->type != RAWFILE_EVENT || record->head.len < sizeof sent) return;
    if (judge->call_count >= APPJUDGE_CALLS) {
        appjudge_pass_over(judge, APPJUDGE_NO_END, NULL);
        return;
    }
    memcpy(&sent, record->payload, sizeof sent);
    open = &judge->calls[judge->call_count];
    judge->call_count++;
    *open = (appjudge_call){.seq = record->head.seq, .due_us = due_of(&sent, record->head.time_us),
                            .call = sent.call, .service = sent.service, .scope = record->head.kind / EV_SCOPE_KINDS};
    open->system += record->system;
    open->system -= 1u;
}

static void result_see(appjudge *judge, const rawfile_record *record) {
    outcall_result result;
    if (record->head.len < sizeof result) return;
    memcpy(&result, record->payload, sizeof result);
    for (uint32_t index = 0; index < judge->call_count; index++) {
        if (!same_place(&judge->calls[index], record) || judge->calls[index].seq != result.go_seq) continue;
        call_ended(judge, index, record->head.time_us);
        return;
    }
}

static void done_see(appjudge *judge, const rawfile_record *record) {
    outcall_done done;
    if (record->head.len < sizeof done) return;
    memcpy(&done, record->payload, sizeof done);
    for (uint32_t index = 0; index < judge->call_count; index++) {
        const appjudge_call *open = &judge->calls[index];
        if (!same_place(open, record) || open->call != done.call || open->service != done.service) continue;
        call_ended(judge, index, record->head.time_us);
        return;
    }
}

void appjudge_call_see(appjudge *judge, const rawfile_record *record, const ev_entry *entry) {
    if (entry == &outcall_go_entry) go_see(judge, record);
    if (entry == &outcall_result_entry) result_see(judge, record);
    if (entry == &outcall_done_entry) done_see(judge, record);
}

void appjudge_calls_overdue(appjudge *judge, const hostsim *sim) {
    int64_t now_us = hostsim_wall_ms(sim) * APPJUDGE_MS_US;
    uint32_t index = 0;
    if (!hostsim_running(sim)) return;
    while (index < judge->call_count) {
        if (late_by(&judge->calls[index], now_us) > most_late(judge)) call_ended(judge, index, now_us);
        else index++;
    }
}
