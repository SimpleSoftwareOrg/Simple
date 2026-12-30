#include "rt/require.h"
#include "systems/venue/people/people/tests/people_bench.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/sim/testfit/testfit.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 262144, TIME_US = 5000 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[BENCH_TEXT_MAX];
static _Alignas(8) unsigned char expected[BENCH_TEXT_MAX];
static people_state people_instance_state;
static venue_people_state shared_state;
static evtest_kit kit;
static bool refusing;
static uint32_t caller_person;
static uint8_t caller_class;

static void refuser_on_known(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) rigor_require(ev_reserve(out, PEOPLE_CALLER_REFUSED, CALLER_REFUSED_BYTES) == NULL);
}

static const ev_handler refuser_handlers[] = {
    {.kind = PEOPLE_CALLER_KNOWN, .least = sizeof(caller_known), .entry = &caller_known_entry,
     .handle = refuser_on_known},
};

static const ev_module refuser_module = {.name = "people.refuser", .handlers = refuser_handlers, .handler_count = 1};

static const ev_instance instances[] = {
    {.module = &people_module, .state = &people_instance_state, .state_bytes = sizeof people_instance_state},
    {.module = &refuser_module},
};

static const ev_instance shared[] = {
    {.module = &venue_people_module, .state = &shared_state, .state_bytes = sizeof shared_state},
};

static const ev_subsystem subsystem = {.name = "people", .catalog = &people_catalog, .instances = instances,
                                       .instance_count = 2};

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const people_seed *seed = evtest_state(bench, "people.seed", NULL);
    evtest_need need = {.seconds = 0, .data_time = false};
    (void)context;
    (void)time_known;
    if (seed != NULL && seed->done == 0u) need.seconds = 1;
    return need;
}

static const evtest_need_config need_config = {.need = bench_need, .wake_selector = "people.seed",
                                               .wake_offset = offsetof(people_seed, wake_s),
                                               .tick_kind = PEOPLE_CLOCK_TICK, .wake_kind = PEOPLE_CLOCK_WAKE};

static const ev_kind_ref inputs[] = {
    {PEOPLE_ADD, &people_add_entry}, {PEOPLE_UPDATE, &people_update_entry}, {PEOPLE_REMOVE, &people_remove_entry},
    {PEOPLE_CALLER_ASK, &caller_ask_entry}, {PEOPLE_CLOCK_TICK, &clock_tick_entry},
};

uint64_t people_bench_conn(void) {
    return 0x1122334455667788u;
}

bool people_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "people.people", .area = area, .area_bytes = sizeof area,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0], .need = &need_config};
    refusing = false;
    caller_person = 1;
    caller_class = CALL_CALLER_PERSON;
    if (evtest_kit_open(&kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_start(&kit, 1, TIME_US) == EVTEST_OK;
}

evtest_kit *people_bench_kit(void) {
    return &kit;
}

const venue_people_people *people_bench_people(void) {
    return evtest_state(&kit.bench, "venue.people", NULL);
}

const people_seed *people_bench_seed(void) {
    return evtest_state(&kit.bench, "people.seed", NULL);
}

void people_bench_refusing(bool value) {
    refusing = value;
}

void people_bench_caller(uint32_t person, uint8_t caller) {
    caller_person = person;
    caller_class = caller;
}

const people_owners *people_bench_owners(void) {
    return evtest_state(&kit.bench, "people.owners", NULL);
}

static uint8_t text_bytes(const char *text) {
    uint8_t counted = 0;
    while (counted < UINT8_MAX && text[counted] != 0) counted++;
    return counted;
}

evtest_rc people_bench_seed_owners(const char *const *emails, uint8_t count) {
    uint8_t lengths[PEOPLE_OWNERS_MAX] = {0, 0, 0, 0};
    char text[PEOPLE_OWNERS_TAIL_MAX + 1] = {0};
    uint32_t used = 0;
    for (uint32_t index = 0; index < count && index < PEOPLE_OWNERS_MAX; index++) {
        lengths[index] = text_bytes(emails[index]);
        if (lengths[index] > PEOPLE_EMAIL_MAX) return EVTEST_ARG;
        memcpy(text + used, emails[index], lengths[index]);
        used += lengths[index];
    }
    people_owners_seeded seeded = {.count = count, .email_1_bytes = lengths[0], .email_2_bytes = lengths[1],
                                   .email_3_bytes = lengths[2], .email_4_bytes = lengths[3]};
    bench_payload payload = {PEOPLE_OWNERS_SEEDED, &seeded, sizeof seeded, text, used};
    return people_bench_fold_payload(&payload);
}

static uint32_t pack(const void *fixed, uint32_t fixed_bytes, const char *first, const char *second) {
    uint32_t first_bytes = first == NULL ? 0u : testfit_u32(strlen(first));
    uint32_t second_bytes = second == NULL ? 0u : testfit_u32(strlen(second));
    if (fixed_bytes + first_bytes + second_bytes > sizeof sent) return 0;
    memset(sent, 0, sizeof sent);
    memcpy(sent, fixed, fixed_bytes);
    if (first_bytes > 0u) memcpy(sent + fixed_bytes, first, first_bytes);
    if (second_bytes > 0u) memcpy(sent + fixed_bytes + first_bytes, second, second_bytes);
    return fixed_bytes + first_bytes + second_bytes;
}

evtest_rc people_bench_fold(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail) {
    uint32_t length = pack(fixed, fixed_bytes, tail, NULL);
    evtest_event event = {.kind = kind, .len = length, .payload = sent, .time_us = TIME_US, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

uint32_t people_bench_person(const char *name, const char *email) {
    uint32_t person = people_bench_people()->n_people + 1u;
    uint32_t length;
    people_added added = {.person = person, .name_bytes = testfit_u16(strlen(name)), .email_bytes = testfit_u16(strlen(email))};
    char text[BENCH_TEXT_MAX];
    (void)snprintf(text, sizeof text, "%s%s", name, email);
    length = pack(&added, sizeof added, text, NULL);
    evtest_event event = {.kind = PEOPLE_ADDED, .len = length, .payload = sent, .time_us = TIME_US, .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK ? person : 0u;
}

void people_bench_fill(uint32_t count) {
    char email[32];
    for (uint32_t person = 1; person <= count; person++) {
        (void)snprintf(email, sizeof email, "member%u@example.test", person);
        rigor_require(people_bench_person("Member", email) != 0u);
    }
}

void people_bench_drop(uint32_t person) {
    people_removed removed = {.person = person};
    rigor_require(people_bench_fold(PEOPLE_REMOVED, &removed, sizeof removed, NULL) == EVTEST_OK);
}

static call_request call_for(uint16_t tool) {
    call_request call = {.starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    call.ticket = (call_ticket){.conn = people_bench_conn(), .person = caller_person, .tool = tool, .caller = caller_class};
    return call;
}

evtest_rc people_bench_deliver(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail) {
    uint32_t length = pack(fixed, fixed_bytes, tail, NULL);
    evtest_event event = {.kind = kind, .len = length, .payload = sent, .time_us = TIME_US, .stored = true};
    return evtest_kit_deliver(&kit, &event);
}

typedef struct sending {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    const char *first;
    const char *second;
} sending;

static evtest_rc send(const sending *request, bool step) {
    uint32_t length = pack(request->fixed, request->fixed_bytes, request->first, request->second);
    evtest_event event = {.kind = request->kind, .len = length, .payload = sent, .time_us = TIME_US, .stored = true};
    return step ? evtest_kit_step(&kit, &event) : evtest_kit_deliver(&kit, &event);
}

evtest_rc people_bench_add(const char *name, const char *email, bool step) {
    people_add request = {.call = call_for(PEOPLE_TOOL_ADD), .name_bytes = testfit_u16(strlen(name)),
                          .email_bytes = testfit_u16(strlen(email))};
    return send(&(sending){PEOPLE_ADD, &request, sizeof request, name, email}, step);
}

evtest_rc people_bench_update(uint32_t person, const char *name, const char *email, bool step) {
    people_update request = {.call = call_for(PEOPLE_TOOL_UPDATE), .person = person,
                             .name_bytes = name == NULL ? 0u : testfit_u16(strlen(name)),
                             .email_bytes = email == NULL ? 0u : testfit_u16(strlen(email)),
                             .name_given = name != NULL, .email_given = email != NULL};
    return send(&(sending){PEOPLE_UPDATE, &request, sizeof request, name, email}, step);
}

evtest_rc people_bench_remove(uint32_t person, bool step) {
    people_remove request = {.call = call_for(PEOPLE_TOOL_REMOVE), .person = person};
    return send(&(sending){PEOPLE_REMOVE, &request, sizeof request, NULL, NULL}, step);
}

evtest_rc people_bench_ask(const char *email, const char *name, bool step) {
    caller_ask ask = {.conn = people_bench_conn(), .email_bytes = testfit_u16(strlen(email)),
                      .name_bytes = testfit_u16(strlen(name))};
    return send(&(sending){PEOPLE_CALLER_ASK, &ask, sizeof ask, email, name}, step);
}

evtest_rc people_bench_tick(void) {
    clock_tick tick = {.missed = 0};
    return send(&(sending){PEOPLE_CLOCK_TICK, &tick, sizeof tick, NULL, NULL}, true);
}

static uint32_t pack_raw(const bench_payload *payload) {
    if (payload->fixed_bytes + payload->tail_bytes > sizeof sent) return 0;
    memset(sent, 0, sizeof sent);
    memcpy(sent, payload->fixed, payload->fixed_bytes);
    if (payload->tail_bytes > 0u) memcpy(sent + payload->fixed_bytes, payload->tail, payload->tail_bytes);
    return payload->fixed_bytes + payload->tail_bytes;
}

evtest_rc people_bench_fold_payload(const bench_payload *payload) {
    evtest_event event = {.kind = payload->kind, .len = pack_raw(payload), .payload = sent, .time_us = TIME_US,
                          .stored = true};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc people_bench_deliver_payload(const bench_payload *payload) {
    evtest_event event = {.kind = payload->kind, .len = pack_raw(payload), .payload = sent, .time_us = TIME_US,
                          .stored = true};
    return evtest_kit_deliver(&kit, &event);
}

uint16_t people_bench_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    return evtest_output(&kit.bench, index, &head, &payload) ? head.kind : EV_NO_KIND;
}

uint32_t people_bench_count(void) {
    return evtest_output_count(&kit.bench);
}

static bool matches(uint32_t index, const bench_payload *payload) {
    uint32_t length = payload->tail_bytes;
    evtest_expect want = {.kind = payload->kind, .len = payload->fixed_bytes + length, .payload = expected};
    if (payload->fixed_bytes + length > sizeof expected) return false;
    memset(expected, 0, sizeof expected);
    memcpy(expected, payload->fixed, payload->fixed_bytes);
    if (length > 0u) memcpy(expected + payload->fixed_bytes, payload->tail, length);
    return evtest_output_is(&kit.bench, index, &want);
}

static bench_payload expectation(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail) {
    return (bench_payload){kind, fixed, fixed_bytes, tail, tail == NULL ? 0u : testfit_u32(strlen(tail))};
}

bool people_bench_answered(uint32_t index, const bench_result *result, const char *text) {
    people_answered answered = {.call = call_for(result->tool), .person = result->person, .holder = result->holder,
                                .text_bytes = text == NULL ? 0u : testfit_u16(strlen(text)),
                                .outcome = result->outcome, .reason = result->reason,
                                .name_given = result->name_given, .email_given = result->email_given};
    bench_payload payload = expectation(PEOPLE_ANSWERED, &answered, sizeof answered, text);
    return matches(index, &payload);
}

bool people_bench_rejected(uint32_t index, const bench_rejection *rejection) {
    people_rejected rejected = {.person = rejection->person, .holder = rejection->holder,
                                .request = rejection->request, .reason = rejection->reason};
    bench_payload payload = expectation(PEOPLE_REJECTED, &rejected, sizeof rejected, NULL);
    return matches(index, &payload);
}

bool people_bench_added(uint32_t index, uint32_t person, const char *name, const char *email) {
    char text[BENCH_TEXT_MAX];
    people_added added = {.person = person, .name_bytes = testfit_u16(strlen(name)), .email_bytes = testfit_u16(strlen(email))};
    (void)snprintf(text, sizeof text, "%s%s", name, email);
    bench_payload payload = expectation(PEOPLE_ADDED, &added, sizeof added, text);
    return matches(index, &payload);
}

bool people_bench_named(uint32_t index, uint32_t person, const char *name) {
    people_named named = {.person = person, .name_bytes = testfit_u16(strlen(name))};
    bench_payload payload = expectation(PEOPLE_NAMED, &named, sizeof named, name);
    return matches(index, &payload);
}

bool people_bench_email_set(uint32_t index, uint32_t person, const char *email) {
    people_email_set event = {.person = person, .email_bytes = testfit_u16(strlen(email))};
    bench_payload payload = expectation(PEOPLE_EMAIL_SET, &event, sizeof event, email);
    return matches(index, &payload);
}

bool people_bench_known(uint32_t index, uint64_t conn, uint32_t person, const char *email) {
    caller_known known = {.conn = conn, .person = person, .email_bytes = testfit_u16(strlen(email))};
    bench_payload payload = expectation(PEOPLE_CALLER_KNOWN, &known, sizeof known, email);
    return matches(index, &payload);
}

bool people_bench_gone(uint32_t index, uint32_t person) {
    caller_gone gone = {.person = person};
    bench_payload payload = expectation(PEOPLE_CALLER_GONE, &gone, sizeof gone, NULL);
    return matches(index, &payload);
}

bool people_bench_removed_fact(uint32_t index, uint32_t person) {
    people_removed removed = {.person = person};
    bench_payload payload = expectation(PEOPLE_REMOVED, &removed, sizeof removed, NULL);
    return matches(index, &payload);
}

bool people_bench_refused(uint32_t index, const char *email, uint8_t reason) {
    caller_refused refused = {.conn = people_bench_conn(), .email_bytes = testfit_u16(strlen(email)), .reason = reason};
    bench_payload payload = expectation(PEOPLE_CALLER_REFUSED, &refused, sizeof refused, email);
    return matches(index, &payload);
}

bool people_bench_seed_next(uint32_t index, uint32_t next, uint8_t done) {
    people_seed_next event = {.next = next, .done = done};
    bench_payload payload = expectation(PEOPLE_SEED_NEXT, &event, sizeof event, NULL);
    return matches(index, &payload);
}
