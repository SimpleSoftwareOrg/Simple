#include "lib/mod/project/catalog/tests/project_bench.h"

#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/sim/testfit/testfit.h"

enum { BENCH_SET = 0, BENCH_HELD = 1 };

static const char bench_branch[] = "main";
static const char bench_label[] = "factory";

static uint16_t len_of(const char *text) {
    return testfit_u16(strlen(text));
}

static uint32_t put_text(unsigned char *payload, uint32_t place, const char *text) {
    uint32_t len = len_of(text);
    memcpy(payload + place, text, len);
    return place + len;
}

static uint32_t set_payload(unsigned char *payload, const project_bench_facts *facts) {
    project_set event = {.project = facts->project, .version = facts->version, .name_bytes = len_of(facts->name),
                         .repository_bytes = len_of(facts->repository), .branch_bytes = sizeof bench_branch - 1u,
                         .label_bytes = sizeof bench_label - 1u, .digest_form = PROJECT_DIGEST_FORM, .state = facts->state, .starts = PROJECT_STARTS_NOBODY,
                         .release = PROJECT_RELEASE_NONE, .forge = PROJECT_FORGE_GITHUB};
    uint32_t place = sizeof event;
    memset(event.digest, facts->digest, sizeof event.digest);
    memcpy(payload, &event, sizeof event);
    place = put_text(payload, place, facts->name);
    place = put_text(payload, place, facts->repository);
    place = put_text(payload, place, bench_branch);
    return put_text(payload, place, bench_label);
}

static project_bench_event *next_event(project_bench_log *log, uint16_t kind) {
    project_bench_event *event = &log->events[log->count];
    log->count++;
    memset(event, 0, sizeof *event);
    event->head = (ev_head){.kind = kind, .seq = 100u + log->count, .time_us = 1000000 * (int64_t)log->count};
    return event;
}

static bool sound(const ev_entry *entry, const project_bench_event *event) {
    return evcat_layout(entry, event->payload, event->len) == EVCAT_VALID &&
           evcat_values(entry, event->payload, event->len) == EVCAT_VALID;
}

bool project_bench_set(project_bench_log *log, const project_bench_facts *facts) {
    project_bench_event *event = next_event(log, BENCH_SET);
    event->len = set_payload(event->payload, facts);
    return sound(&project_set_entry, event);
}

bool project_bench_held(project_bench_log *log, const project_held *given, const char *note) {
    project_bench_event *event = next_event(log, BENCH_HELD);
    project_held held = *given;
    held.note_bytes = len_of(note);
    memcpy(event->payload, &held, sizeof held);
    event->len = put_text(event->payload, sizeof held, note);
    return sound(&project_held_entry, event);
}

static ev_bytes tail_of(const project_bench_event *event, uint32_t fixed) {
    return (ev_bytes){.bytes = event->payload + fixed, .len = event->len - fixed};
}

void project_bench_fold(project_book *book, const project_bench_log *log, uint32_t first) {
    for (uint32_t index = first; index < log->count; index++) {
        const project_bench_event *event = &log->events[index];
        project_set set;
        project_held held;
        memcpy(&set, event->payload, sizeof set);
        memcpy(&held, event->payload, sizeof held);
        if (event->head.kind == BENCH_SET) project_book_on_set(book, &event->head, &set, tail_of(event, sizeof set));
        else project_book_on_held(book, &event->head, &held, tail_of(event, sizeof held));
    }
}

project_answer project_bench_ask(const project_book *book, const project_bench_facts *facts) {
    static _Alignas(8) unsigned char payload[PROJECT_BENCH_PAYLOAD];
    uint32_t len = set_payload(payload, facts);
    project_set set;
    memcpy(&set, payload, sizeof set);
    return project_may_set(book, &set, (ev_bytes){.bytes = payload + PROJECT_SET_BYTES, .len = len - PROJECT_SET_BYTES});
}
