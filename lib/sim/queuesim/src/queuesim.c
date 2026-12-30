#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/sim/queuesim/queuesim.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    LINE_AREA_BYTES = 8388608,
    LINE_SCRATCH_BYTES = 4194304,
    LINE_FIRST_CALL = 7001,
    LINE_BUDGET_MS = 5000,
    LINE_MISSED_S = 60,
    LINE_TICKS_MAX = 64,
    LINE_START_S = 1769940000,
    LINE_US_PER_S = 1000000
};

enum { FIRST_START = 1, START_AFTER_RESTART };

typedef struct line_run {
    const queuesim_place *place;
    const outcall_calls *calls;
    queuesim_result *result;
    evstep_area area;
    uint64_t next_seq;
    uint32_t now_s;
    uint32_t step_gos;
    uint32_t last_of_step;
    uint32_t last_of_service[OUTCALL_QUEUE_SERVICES];
    uint32_t gos[OUTCALL_QUEUE_SLOTS];
    uint32_t dones[OUTCALL_QUEUE_SLOTS];
} line_run;

static _Alignas(8) unsigned char line_area[LINE_AREA_BYTES];
static _Alignas(8) unsigned char line_scratch[LINE_SCRATCH_BYTES];
static line_run line;
static outcall_calls line_before;

static const outcall_calls *calls_of(const queuesim_place *place) {
    for (uint16_t index = 0; index < place->system->subsystem_count; index++) {
        const ev_subsystem *subsystem = &place->system->subsystems[index];
        if (subsystem->catalog->scope != place->want / EV_SCOPE_KINDS) continue;
        for (uint16_t number = 0; number < subsystem->instance_count; number++) {
            const outcall_state *state = subsystem->instances[number].state;
            if (subsystem->instances[number].module == &outcall_module) return &state->calls;
        }
    }
    return NULL;
}

static bool open_line(const queuesim_place *place, queuesim_result *result) {
    memset(&line, 0, sizeof line);
    memset(result, 0, sizeof *result);
    line.place = place;
    line.result = result;
    line.calls = calls_of(place);
    if (line.calls == NULL || place->services == 0u || place->services > OUTCALL_QUEUE_SERVICES) return false;
    memset(line_area, 0, sizeof line_area);
    line.area = (evstep_area){.bytes = line_area, .used = 0, .cap = sizeof line_area};
    line.next_seq = 1u;
    line.now_s = LINE_START_S;
    evplan_clear_states(place->plan, place->number);
    return true;
}

static void count_go(const outcall_go *sent) {
    uint32_t index = sent->call - LINE_FIRST_CALL;
    uint32_t *last;
    if (index >= OUTCALL_QUEUE_SLOTS || sent->service == 0u || sent->service > line.place->services) {
        line.result->others += 1u;
        return;
    }
    last = &line.last_of_service[sent->service - 1u];
    if (sent->call <= *last || sent->call <= line.last_of_step) line.result->out_of_order += 1u;
    *last = sent->call;
    line.last_of_step = sent->call;
    line.gos[index] += 1u;
    line.step_gos += 1u;
}

static void count_done(const outcall_done *ended) {
    uint32_t index = ended->call - LINE_FIRST_CALL;
    if (index < OUTCALL_QUEUE_SLOTS) line.dones[index] += 1u;
    else line.result->others += 1u;
}

static void read_record(const rawfile_record *record) {
    outcall_go sent;
    outcall_done ended;
    if (record->head.kind == line.place->go && record->head.len == sizeof sent) {
        memcpy(&sent, record->payload, sizeof sent);
        count_go(&sent);
    }
    if (record->head.kind == line.place->done && record->head.len == sizeof ended) {
        memcpy(&ended, record->payload, sizeof ended);
        count_done(&ended);
    }
}

static void read_step(const evstep_result *step) {
    uint32_t offset = step->start;
    uint32_t end = step->start + step->bytes;
    rawfile_record record;
    line.step_gos = 0;
    line.last_of_step = 0;
    while (offset < end && rawfile_parse(line_area + offset, end - offset, offset, &record)) {
        offset += record.size;
        read_record(&record);
    }
    if (line.step_gos > line.result->most_gos) line.result->most_gos = line.step_gos;
}

static ev_head next_head(uint16_t kind, uint32_t len) {
    return (ev_head){.len = len, .kind = kind, .seq = line.next_seq, .time_us = (int64_t)line.now_s * LINE_US_PER_S};
}

static bool step_line(uint16_t kind, const void *payload, uint32_t len) {
    evstep_engine engine = {.plan = line.place->plan, .scratch = line_scratch, .scratch_bytes = sizeof line_scratch};
    evstep_input input = {.system = line.place->number, .head = next_head(kind, len), .payload = payload};
    evstep_result step;
    if (evstep_run(&engine, &input, &line.area, &step) != EVSTEP_DONE) return false;
    line.next_seq = step.next_seq;
    read_step(&step);
    return true;
}

static bool start_line(uint64_t starts) {
    ev_started started = {.starts = starts};
    return step_line(EV_KIND_STARTED, &started, sizeof started);
}

static bool tick_line(uint32_t missed) {
    clock_tick tick = {.missed = missed};
    line.now_s += missed + 1u;
    tick.at_s = line.now_s;
    tick.asked_s = line.now_s;
    return step_line(line.place->tick, &tick, sizeof tick);
}

static bool put_want(const outcall_want *want) {
    ev_head head = next_head(line.place->want, sizeof *want);
    rawfile_event event = {.head = head};
    unsigned char *place = line_area + line.area.used;
    uint32_t room = line.area.cap - line.area.used;
    uint32_t size;
    event.system = line.place->number;
    event.system += 1u;
    size = rawfile_put_event(place, room, &event);
    if (size == 0u) return false;
    memcpy(place + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, want, sizeof *want);
    if (!rawfile_seal(place, size)) return false;
    line.area.used += size;
    line.next_seq += 1u;
    evstep_fold(line.place->plan, line.place->number, &head, place + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES);
    return true;
}

static bool fill_line(void) {
    for (uint16_t index = 0; index < OUTCALL_QUEUE_SLOTS; index++) {
        outcall_want want = {.call = LINE_FIRST_CALL + index, .operation = 1, .budget_ms = LINE_BUDGET_MS,
                             .attempts_max = 1};
        want.service = index % line.place->services;
        want.service += 1u;
        if (!put_want(&want)) return false;
    }
    line.result->waiting = line.calls->count;
    return true;
}

static bool replay_line(void) {
    uint32_t offset = 0;
    rawfile_record record;
    line_before = *line.calls;
    evplan_clear_states(line.place->plan, line.place->number);
    while (offset < line.area.used) {
        ev_head head;
        if (!rawfile_parse(line_area + offset, line.area.used - offset, offset, &record)) return false;
        head = evstep_head_of(&record);
        evstep_fold(line.place->plan, line.place->number, &head, record.payload);
        offset += record.size;
    }
    line.result->same_after_replay = memcmp(&line_before, line.calls, sizeof line_before) == 0;
    return true;
}

static bool restart_line(void) {
    if (!replay_line() || !start_line(START_AFTER_RESTART)) return false;
    line.result->kept = line.calls->count;
    return true;
}

static bool drain_line(void) {
    for (uint32_t ticks = 0; ticks < LINE_TICKS_MAX && line.calls->count > 0u; ticks++) {
        if (!tick_line(LINE_MISSED_S)) return false;
    }
    line.result->left = line.calls->count;
    return true;
}

static void count_once(void) {
    for (uint32_t index = 0; index < OUTCALL_QUEUE_SLOTS; index++) {
        if (line.gos[index] == 1u) line.result->went_once += 1u;
        if (line.dones[index] == 1u) line.result->ended_once += 1u;
    }
}

bool queuesim_run(const queuesim_place *place, queuesim_result *result) {
    if (!open_line(place, result) || !start_line(FIRST_START) || !fill_line() || !tick_line(0u)) return false;
    result->first_gos = line.step_gos;
    if (!restart_line() || !drain_line()) return false;
    count_once();
    return true;
}
