#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/src/evplan_internal.h"

enum { SPAN_OF_KINDS, SPAN_OF_REFS, SPAN_OF_INSTANCES, TABLE_SPANS };

typedef struct evplan_span {
    const unsigned char *start;
    size_t bytes;
} evplan_span;

typedef struct evplan_holder {
    evplan_seat seat;
    uint16_t number;
    evplan_span span;
} evplan_holder;

static void make_span(const void *start, size_t bytes, evplan_span *span) {
    span->start = start;
    span->bytes = bytes;
}

static bool span_of(const evplan_seat *seat, evplan_span *span) {
    const ev_instance *instance = seat->instance;
    if (instance == NULL || instance->state == NULL || instance->state_bytes == 0) return false;
    make_span(instance->state, instance->state_bytes, span);
    return true;
}

static bool initial_span_of(const evplan_seat *seat, evplan_span *span) {
    const ev_instance *instance = seat->instance;
    if (instance == NULL || instance->initial == NULL || instance->state_bytes == 0) return false;
    make_span(instance->initial, instance->state_bytes, span);
    return true;
}

static uint64_t overlap(const evplan_span *left, const evplan_span *right) {
    const evplan_span *lower = left->start < right->start ? left : right;
    const evplan_span *upper = lower == left ? right : left;
    size_t apart = (size_t)(upper->start - lower->start);
    if (apart >= lower->bytes) return 0;
    return lower->bytes - apart < upper->bytes ? lower->bytes - apart : upper->bytes;
}

bool evplan_states_meet(const evplan_instance *left, const evplan_instance *right) {
    evplan_span first;
    evplan_span second;
    if (left->state == NULL || right->state == NULL) return false;
    make_span(left->state, left->module->state_bytes, &first);
    make_span(right->state, right->module->state_bytes, &second);
    return overlap(&first, &second) > 0;
}

static void table_spans(const evplan_tables *tables, evplan_span spans[TABLE_SPANS]) {
    make_span(tables->kinds, tables->kind_cap * sizeof *tables->kinds, &spans[SPAN_OF_KINDS]);
    make_span(tables->refs, tables->ref_cap * sizeof *tables->refs, &spans[SPAN_OF_REFS]);
    make_span(tables->instances, tables->instance_cap * sizeof *tables->instances, &spans[SPAN_OF_INSTANCES]);
}

bool evplan_tables_meet(const evplan_tables *left, const evplan_tables *right) {
    evplan_span first[TABLE_SPANS];
    evplan_span second[TABLE_SPANS];
    table_spans(left, first);
    table_spans(right, second);
    for (uint32_t index = 0; index < TABLE_SPANS * TABLE_SPANS; index++) {
        if (overlap(&first[index / TABLE_SPANS], &second[index % TABLE_SPANS]) > 0) return true;
    }
    return false;
}

bool evplan_memory_meets(const void *left, size_t left_bytes, const void *right, size_t right_bytes) {
    evplan_span first;
    evplan_span second;
    if (left == NULL || right == NULL) return false;
    make_span(left, left_bytes, &first);
    make_span(right, right_bytes, &second);
    return overlap(&first, &second) > 0;
}

static bool meets_a_state(const evplan *plan, const evplan_instance *wanted) {
    for (uint16_t system = 0; system < evplan_system_count(plan); system++) {
        uint16_t count = evplan_instance_count(plan, system);
        for (uint16_t number = 0; number < count; number++) {
            const evplan_instance *instance = evplan_instance_at(plan, system, number);
            if (instance != NULL && evplan_states_meet(instance, wanted)) return true;
        }
    }
    return false;
}

bool evplan_stands_apart(const evplan *left, const evplan *right) {
    for (uint16_t system = 0; system < evplan_system_count(right); system++) {
        uint16_t count = evplan_instance_count(right, system);
        for (uint16_t number = 0; number < count; number++) {
            const evplan_instance *instance = evplan_instance_at(right, system, number);
            if (instance != NULL && meets_a_state(left, instance)) return false;
        }
    }
    return true;
}

typedef struct evplan_clash {
    const evplan_holder *later;
    const evplan_holder *earlier;
    uint64_t bytes;
    uint64_t limit;
} evplan_clash;

static void report_overlap(evwire_report *report, const evplan_clash *clash) {
    const evplan_holder *later = clash->later;
    const evplan_holder *earlier = clash->earlier;
    evplan_fault fault;
    evplan_fault_clear(&fault);
    fault.system = later->seat.place.system;
    fault.subsystem = later->seat.place.subsystem;
    fault.instance = later->seat.place.instance;
    fault.kind = earlier->seat.place.system;
    fault.other = earlier->number;
    fault.bytes = clash->bytes;
    fault.limit = clash->limit;
    evplan_report(report, EVWIRE_OK, &fault);
}

static bool clashes_before(const ev_application *application, const evplan_holder *later, evwire_report *report) {
    evplan_holder earlier;
    for (uint16_t system = 0; system <= later->seat.place.system; system++) {
        for (earlier.number = 0; evplan_seat_at(application, system, earlier.number, &earlier.seat); earlier.number++) {
            uint64_t bytes;
            if (system == later->seat.place.system && earlier.number == later->number) break;
            bytes = span_of(&earlier.seat, &earlier.span) ? overlap(&earlier.span, &later->span) : 0;
            if (bytes == 0) continue;
            const evplan_clash clash = {later, &earlier, bytes, 0};
            report_overlap(report, &clash);
            return true;
        }
    }
    return false;
}

static bool initial_clashes(const ev_application *application, const evplan_holder *later, evwire_report *report) {
    evplan_holder owner;
    for (uint16_t system = 0; system < EV_MAX_SYSTEMS; system++) {
        for (owner.number = 0; evplan_seat_at(application, system, owner.number, &owner.seat); owner.number++) {
            uint64_t bytes = span_of(&owner.seat, &owner.span) ? overlap(&owner.span, &later->span) : 0;
            if (bytes == 0) continue;
            const evplan_clash clash = {later, &owner, bytes, 1};
            report_overlap(report, &clash);
            return true;
        }
    }
    return false;
}

static evplan_rc states_shared(const ev_application *application, evwire_report *report) {
    evplan_holder later;
    for (uint16_t system = 0; system < EV_MAX_SYSTEMS; system++) {
        for (later.number = 0; evplan_seat_at(application, system, later.number, &later.seat); later.number++) {
            if (!span_of(&later.seat, &later.span)) continue;
            if (clashes_before(application, &later, report)) return EVPLAN_STATE_SHARED;
        }
    }
    return EVPLAN_OK;
}

static evplan_rc initials_shared(const ev_application *application, evwire_report *report) {
    evplan_holder reader;
    for (uint16_t system = 0; system < EV_MAX_SYSTEMS; system++) {
        for (reader.number = 0; evplan_seat_at(application, system, reader.number, &reader.seat); reader.number++) {
            if (!initial_span_of(&reader.seat, &reader.span)) continue;
            if (initial_clashes(application, &reader, report)) return EVPLAN_STATE_SHARED;
        }
    }
    return EVPLAN_OK;
}

evplan_rc evplan_state_shared(const ev_application *application, evwire_report *report) {
    if (states_shared(application, report) != EVPLAN_OK) return EVPLAN_STATE_SHARED;
    return initials_shared(application, report);
}
