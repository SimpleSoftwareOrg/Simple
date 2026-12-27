#include <string.h>

#include "lib/rt/evrehearse/src/evrehearse_internal.h"

static const evrehearse_kind *fresh_find(const evrehearse *run, uint16_t system, uint16_t kind) {
    for (uint32_t index = 0; index < run->config.kind_count; index++) {
        const evrehearse_kind *row = &run->config.kinds[index];
        if (row->system == system && row->kind == kind) return row;
    }
    return NULL;
}

static evrehearse_use fresh_use(const evrehearse *run, const rawfile_record *record) {
    const evrehearse_kind *row;
    if (record->system == 0 || (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED)) return EVREHEARSE_NO_USE;
    if (record->type == RAWFILE_EVENT && record->head.cause == 0 && !run->importing) return EVREHEARSE_NO_USE;
    row = fresh_find(run, (record->system - 1u) & UINT16_MAX, record->head.kind);
    return row == NULL ? EVREHEARSE_NO_USE : row->use;
}

bool evrehearse_is_fresh(const evrehearse *run, const rawfile_record *record) {
    evrehearse_use use = fresh_use(run, record);
    return use == EVREHEARSE_FRESH || use == EVREHEARSE_ASKS;
}

bool evrehearse_is_beside(const evrehearse *run, const rawfile_record *record) {
    return fresh_use(run, record) == EVREHEARSE_BESIDE;
}

bool evrehearse_waits(const evrehearse *run, uint16_t system) {
    return run->waiting[system].open || run->waiting[system].due;
}

static void wait_for_answer(evrehearse *run, const rawfile_record *record) {
    if (fresh_use(run, record) == EVREHEARSE_ASKS) {
        evrehearse_waiting *own = &run->waiting[record->system - 1u];
        own->asked = record->head.seq;
        own->open = true;
    }
    if (run->asker != 0 && run->waiting[run->asker - 1u].asked != 0) {
        evrehearse_waiting *asker = &run->waiting[run->asker - 1u];
        asker->answer = record->head.seq;
        asker->answers_from = record->system;
        asker->due = true;
    }
}

static void wait_ends(evrehearse *run, const rawfile_record *record) {
    const rawfile_origin *origin = &record->origin;
    evrehearse_waiting *own = &run->waiting[record->system - 1u];
    evrehearse_waiting *asker = &run->waiting[origin->system - 1u];
    if (origin->seq >= asker->asked) asker->open = false;
    if (own->answers_from == origin->system && origin->seq >= own->answer) own->due = false;
}

void evrehearse_wait(evrehearse *run, const rawfile_record *record) {
    if (!evrehearse_is_fresh(run, record)) return;
    if (record->type == RAWFILE_EVENT) {
        wait_for_answer(run, record);
    } else if (record->origin.system != 0 && record->origin.system <= EV_MAX_SYSTEMS) {
        wait_ends(run, record);
    }
}

static bool fresh_row_holds(const evrehearse *run, const evrehearse_kind *row) {
    if (row->use < EVREHEARSE_FRESH || row->use > EVREHEARSE_BESIDE) return false;
    return fresh_find(run, row->system, row->kind) == row && evrehearse_at(run, row->system, row->kind) != NULL;
}

static bool fresh_route_holds(const evrehearse *run, const ev_route *route) {
    const evrehearse_kind *from = fresh_find(run, route->from, route->from_kind);
    const evrehearse_kind *into = fresh_find(run, route->into, route->into_kind);
    return from == NULL || from->use == EVREHEARSE_BESIDE || (into != NULL && into->use != EVREHEARSE_BESIDE);
}

bool evrehearse_kinds_hold(const evrehearse *run) {
    const evrehearse_config *config = &run->config;
    if (config->kind_count == 0) return true;
    if (config->old_version != 0 || config->kinds == NULL) return false;
    for (uint32_t index = 0; index < config->kind_count; index++) {
        if (!fresh_row_holds(run, &config->kinds[index])) return false;
    }
    for (uint16_t route = 0; route < config->application->route_count; route++) {
        if (!fresh_route_holds(run, &config->application->routes[route])) return false;
    }
    return true;
}

static bool talk_keep(evrehearse *run, const rawfile_record *record) {
    if (record->size > run->slot_bytes - run->step.talk_bytes) return false;
    memcpy(evrehearse_talked(run) + run->step.talk_bytes, record->bytes, record->size);
    run->step.talk_bytes += record->size;
    return evdry_add(run->config.systems[record->system - 1u], record) == EVDRY_OK;
}

static bool talk_keep_all(evrehearse *run, const unsigned char *bytes, uint32_t count, uint64_t *others) {
    rawfile_record record;
    for (uint32_t place = 0; place < count; place += record.size) {
        if (!rawfile_parse(bytes + place, count - place, place, &record)) return false;
        if (!evrehearse_is_fresh(run, &record)) {
            (*others)++;
        } else if (!talk_keep(run, &record)) {
            return false;
        }
    }
    return true;
}

static bool talk_deliver(evrehearse *run, const rawfile_record *record, const ev_route *route) {
    evdry *dry = run->config.systems[route->into];
    rawfile_origin origin = {.system = record->system, .seq = record->head.seq, .offset = run->step.place.offset};
    evstep_input input = {.system = route->into, .stored = true, .origin = &origin, .payload = record->payload};
    evstep_area area = {.bytes = evrehearse_tried(run), .used = 0, .cap = run->slot_bytes};
    evstep_result result = {0};
    bool good;
    input.head = (ev_head){.len = record->head.len, .kind = route->into_kind, .seq = evdry_next_seq(dry), .time_us = record->head.time_us};
    good = evdry_try(dry, &input, &area, &result) == EVDRY_OK && talk_keep_all(run, area.bytes, result.bytes, &run->report.dropped);
    memset(area.bytes, 0, area.used);
    evrehearse_at(run, route->into, route->into_kind)->made++;
    return good;
}

static bool talk_send(evrehearse *run, const rawfile_record *record) {
    const ev_application *application = run->config.application;
    if (record->type != RAWFILE_EVENT) return true;
    for (uint16_t index = 0; index < application->route_count; index++) {
        const ev_route *route = &application->routes[index];
        if (route->from + 1u != record->system || route->from_kind != record->head.kind) continue;
        if (!talk_deliver(run, record, route)) return false;
    }
    return true;
}

bool evrehearse_talk(evrehearse *run) {
    rawfile_record record;
    uint64_t judged = 0;
    if (run->config.kind_count == 0) return true;
    if (!talk_keep_all(run, run->step.made, run->step.made_bytes, &judged)) return false;
    for (uint32_t place = 0; place < run->step.talk_bytes; place += record.size) {
        if (!rawfile_parse(run->step.talk + place, run->step.talk_bytes - place, place, &record)) return false;
        if (!talk_send(run, &record)) return false;
    }
    return true;
}
