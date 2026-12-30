#include "lib/sim/testfit/testfit.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/view/rows/rows.h"
#include "systems/house/cases/cases_audit/cases_audit.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum { AREA_BYTES = 1048576, JOURNAL_BYTES = 4194304, SENT_BYTES = CALL_REQUEST_BYTES + ASK_BENCH_TAIL_MAX + 16 };

enum { PEOPLE_ROOM = 256, FORMAT_ROOM = 1024 };

const int64_t ask_bench_time_us = 1797000000000000;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(cases_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static char formatted[FORMAT_ROOM];
static cases_keep_state keep_state;
static cases_file_state file_state;
static cases_audit_state audit_state;
static cases_media_state media_state;
static house_roles_state roles_state;
static int64_t now_us;
static evtest_kit kit;
static unsigned char people_payload[PEOPLE_ROOM];

static const ev_instance instances[] = {
    {.module = &cases_keep_module, .state = &keep_state, .state_bytes = sizeof keep_state},
    {.module = &cases_file_module, .state = &file_state, .state_bytes = sizeof file_state},
    {.module = &cases_audit_module, .state = &audit_state, .state_bytes = sizeof audit_state},
    {.module = &cases_media_module, .state = &media_state, .state_bytes = sizeof media_state},
    {.module = &cases_ask_module},
};

static const ev_instance shared[] = {
    {.module = &house_roles_module, .state = &roles_state, .state_bytes = sizeof roles_state},
};

static const ev_subsystem subsystem = {.name = "cases", .catalog = &cases_catalog, .instances = instances, .instance_count = 5};

static const ev_kind_ref inputs[] = {
    {CASES_CALL_ASKED, &call_asked_entry},
};

static bool ask_bench_start(void) {
    evtest_config config = {.system_name = "house", .subsystem = &subsystem, .foreign = &house_foreign, .shared = shared,
                            .shared_count = 1, .module = "cases.ask", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = ASK_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

uint32_t ask_bench_length(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) length++;
    return length;
}

evtest_rc ask_bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

static void person(uint32_t number, const char *name, const char *email) {
    unsigned char *payload = people_payload;
    people_added added = {.person = number, .name_bytes = ask_bench_length(name) & UINT16_MAX,
                          .email_bytes = ask_bench_length(email) & UINT16_MAX};
    memcpy(payload, &added, sizeof added);
    memcpy(payload + sizeof added, name, added.name_bytes);
    memcpy(payload + sizeof added + added.name_bytes, email, added.email_bytes);
    testfit_sure(ask_bench_fold(HOUSE_FOREIGN_PEOPLE_ADDED, payload, (sizeof added + added.name_bytes + added.email_bytes) & UINT32_MAX) == EVTEST_OK);
}

static void people(void) {
    unsigned char *payload = people_payload;
    people_owners_seeded seeded = {.count = 1, .email_1_bytes = 17};
    people_removed removed = {.person = ASK_BENCH_GONE};
    ev_started started = {.starts = ASK_BENCH_STARTS};
    person(ASK_BENCH_OWNER, "owner-a", "OWNER@example.com");
    person(ASK_BENCH_STAFF, "staff-a", "staff-a@example.com");
    person(ASK_BENCH_GONE, "staff-gone", "gone@example.com");
    person(ASK_BENCH_OTHER, "staff-b", "staff-b@example.com");
    memcpy(payload, &seeded, sizeof seeded);
    memcpy(payload + sizeof seeded, "owner@example.com", seeded.email_1_bytes);
    testfit_sure(ask_bench_fold(HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, payload, (sizeof seeded + seeded.email_1_bytes) & UINT32_MAX) == EVTEST_OK);
    testfit_sure(ask_bench_fold(HOUSE_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed) == EVTEST_OK);
    testfit_sure(ask_bench_fold(EV_KIND_STARTED, &started, sizeof started) == EVTEST_OK);
}

bool ask_bench_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) opened = ask_bench_start();
    if (!opened) return false;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    now_us = ask_bench_time_us;
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    people();
    return true;
}

void ask_bench_at(int64_t time_us) {
    now_us = time_us;
}

const cases_book *ask_bench_book(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "cases.book", &bytes);
}

const cases_text *ask_bench_text(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "cases.text", &bytes);
}

evtest_rc ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes) {
    evtest_event event = {.kind = CASES_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent, .time_us = now_us,
                          .stored = true};
    if (tail_bytes > ASK_BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0u) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc ask_bench_ask_as(uint16_t tool, uint32_t person_number, const char *arguments) {
    uint32_t length = ask_bench_length(arguments);
    call_request call = {.ticket = {.conn = ASK_BENCH_CONN, .person = person_number, .tool = tool, .caller = CALL_CALLER_PERSON},
                         .starts = ASK_BENCH_STARTS, .address = {.system = ASK_BENCH_SYSTEM, .slot = ASK_BENCH_SLOT}, .args_bytes = length};
    return ask_bench_send(&call, arguments, length);
}

uint32_t ask_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t ask_bench_output_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

bool ask_bench_output_of(uint16_t kind, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    for (uint32_t index = 0; index < ask_bench_outputs(); index++) {
        if (!evtest_output(&kit.bench, index, &head, payload) || head.kind != kind) continue;
        *bytes = head.len;
        return true;
    }
    return false;
}

const char *ask_bench_reply(bool *is_error) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    call_reply fixed;
    core_buf_t buffer;
    if (!ask_bench_output_of(CASES_CALL_REPLY, &payload, &bytes) || bytes < CALL_REPLY_BYTES) return NULL;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != ASK_BENCH_CONN || !core_buf_init(&buffer, rendered, ROWS_TEXT_MAX + 1u)) return NULL;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return NULL;
    rendered[core_buf_str(&buffer).len] = 0;
    *is_error = fixed.is_error != 0u;
    return rendered;
}

bool ask_bench_viewed(cases_viewed *seen) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    uint32_t last = ask_bench_outputs();
    if (last == 0u || ask_bench_output_kind(last - 1u) != CASES_VIEWED) return false;
    if (!ask_bench_output_of(CASES_VIEWED, &payload, &bytes) || bytes != sizeof *seen) return false;
    memcpy(seen, payload, sizeof *seen);
    return true;
}

static bool last_error;

static bool answer_with(uint16_t tool, uint32_t person_number, const char *arguments, const char *text) {
    const char *reply = NULL;
    last_error = false;
    if (ask_bench_ask_as(tool, person_number, arguments) != EVTEST_OK) return false;
    reply = ask_bench_reply(&last_error);
    if (reply != NULL && strcmp(reply, text) != 0) (void)fprintf(stderr, "reply: [%s]\nwanted: [%s]\n", reply, text);
    return reply != NULL && strcmp(reply, text) == 0;
}

bool ask_bench_answer_is(uint16_t tool, uint32_t person_number, const char *arguments, const char *text) {
    return answer_with(tool, person_number, arguments, text) && !last_error;
}

bool ask_bench_refused_is(uint16_t tool, uint32_t person_number, const char *arguments, const char *text) {
    return answer_with(tool, person_number, arguments, text) && last_error && ask_bench_outputs() == 2u;
}

bool ask_bench_seen_is(uint8_t action, uint8_t outcome, uint32_t case_id, uint16_t items) {
    cases_viewed seen;
    if (!ask_bench_viewed(&seen)) return false;
    if (seen.conn != ASK_BENCH_CONN || seen.caller != CALL_CALLER_PERSON) return false;
    return seen.action == action && seen.outcome == outcome && seen.case_id == case_id && seen.items == items;
}

evtest_rc ask_bench_fold_outputs(void) {
    return evtest_kit_fold_outputs(&kit);
}

uint32_t ask_bench_open(const char *arguments) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    cases_case_set event;
    if (ask_bench_ask_as(CASES_TOOL_OPEN, ASK_BENCH_OWNER, arguments) != EVTEST_OK || ask_bench_outputs() != 3u) return 0;
    if (!ask_bench_output_of(CASES_CASE_SET, &payload, &bytes) || bytes < sizeof event) return 0;
    memcpy(&event, payload, sizeof event);
    return ask_bench_fold_outputs() == EVTEST_OK ? event.case_id : 0u;
}

bool ask_bench_preset(const cases_keep_state *state) {
    if (evtest_kit_preset(&kit, "cases.book", &state->book, sizeof state->book) != EVTEST_OK) return false;
    return evtest_kit_preset(&kit, "cases.text", &state->text, sizeof state->text) == EVTEST_OK;
}

uint32_t ask_bench_number_after(const char *text, const char *label) {
    const char *place = text == NULL ? NULL : strstr(text, label);
    if (place == NULL) return 0;
    return strtoul(place + ask_bench_length(label), NULL, 10) & UINT32_MAX;
}

const char *ask_bench_more(uint32_t number, const char *tail) {
    size_t used = strlen(formatted);
    (void)snprintf(formatted + used, sizeof formatted - used, "%u%s", number, tail);
    return formatted;
}

const char *ask_bench_join(const char *head, uint32_t number, const char *tail) {
    (void)snprintf(formatted, sizeof formatted, "%s", head);
    return ask_bench_more(number, tail);
}

bool ask_bench_preset_file(const cases_file_state *state) {
    if (evtest_kit_preset(&kit, "cases.people", &state->people, sizeof state->people) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "cases.entries", &state->entries, sizeof state->entries) != EVTEST_OK) return false;
    return evtest_kit_preset(&kit, "cases.actions", &state->actions, sizeof state->actions) == EVTEST_OK;
}

const cases_people *ask_bench_people(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "cases.people", &bytes);
}

const cases_entries *ask_bench_entries(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "cases.entries", &bytes);
}

const cases_actions *ask_bench_actions(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "cases.actions", &bytes);
}

uint32_t ask_bench_count_of(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < ask_bench_outputs(); index++) {
        if (ask_bench_output_kind(index) == kind) found++;
    }
    return found;
}

bool ask_bench_did(uint16_t tool, uint32_t person_number, const char *arguments) {
    bool is_error = true;
    if (ask_bench_ask_as(tool, person_number, arguments) != EVTEST_OK || ask_bench_outputs() != 3u) return false;
    if (ask_bench_reply(&is_error) == NULL || is_error || ask_bench_count_of(CASES_VIEWED) != 1u) return false;
    return ask_bench_fold_outputs() == EVTEST_OK;
}

const char *ask_bench_fill(const char *pattern, uint32_t first, uint32_t second) {
    static char filled[FORMAT_ROOM];
    uint32_t numbers[2] = {first, second};
    uint32_t next = 0;
    size_t used = 0;
    for (const char *place = pattern; *place != 0 && used + 16u < sizeof filled; place++) {
        if (*place != '#') {
            filled[used] = *place;
            used++;
            continue;
        }
        used += (size_t)snprintf(filled + used, sizeof filled - used, "%u", (unsigned)numbers[next & 1u]);
        next++;
    }
    filled[used] = 0;
    return filled;
}
