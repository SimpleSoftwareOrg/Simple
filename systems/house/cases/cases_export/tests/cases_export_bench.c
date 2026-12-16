#include "systems/house/cases/cases_export/tests/cases_export_bench.h"

#include <stdio.h>
#include <string.h>

#include "lib/view/rows/rows.h"
#include "systems/house/cases/cases_gate/cases_gate.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/cases/cases_media/cases_media.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum { AREA_BYTES = 1048576, JOURNAL_BYTES = 4194304, SENT_BYTES = 4096, REPLY_ROOM = 4096, OWNER_BYTES = 17, SECOND_BYTES = 18 };

const int64_t export_time_us = 1797000000000000;

static const char *const emails[4] = {"", "owner@example.com", "staff-a@example.com", "second@example.com"};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char shown[REPLY_ROOM];
static cases_keep_state keep_state;
static cases_media_state media_state;
static cases_export_state export_state;
static cases_export_scratch scratch;
static house_roles_state roles_state;
static int64_t now_us;
static evtest_kit kit;

static const ev_instance instances[] = {
    {.module = &cases_keep_module, .state = &keep_state, .state_bytes = sizeof keep_state},
    {.module = &cases_media_module, .state = &media_state, .state_bytes = sizeof media_state},
    {.module = &cases_gate_module},
    {.module = &cases_export_module, .state = &export_state, .state_bytes = sizeof export_state},
};

static const ev_instance shared[] = {
    {.module = &house_roles_module, .state = &roles_state, .state_bytes = sizeof roles_state},
};

static const ev_subsystem subsystem = {.name = "cases", .catalog = &cases_catalog, .instances = instances, .instance_count = 4};

static const ev_kind_ref inputs[] = {
    {CASES_UPLOAD_ASKED, &upload_asked_entry},
    {CASES_UPLOAD_FINISHED, &upload_finished_entry},
    {CASES_ACCESS_SET, &cases_access_set_entry},
    {CASES_ERASED, &cases_erased_entry},
    {CASES_EXPORT_WRITTEN, &export_written_entry},
    {CASES_CALL_ASKED, &call_asked_entry},
    {CASES_CLOCK_TICK, &clock_tick_entry},
    {HOUSE_FOREIGN_PEOPLE_REMOVED, &people_removed_entry},
    {HOUSE_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry},
    {HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry},
};

static bool start(void) {
    evtest_config config = {.system_name = "house", .subsystem = &subsystem, .foreign = &house_foreign, .shared = shared,
                            .shared_count = 1, .module = "cases.export", .area = area, .area_bytes = sizeof area, .scratch = &scratch,
                            .scratch_bytes = sizeof scratch, .system_number = 6};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static evtest_event event_of(uint16_t kind, uint32_t bytes) {
    return (evtest_event){.kind = kind, .len = bytes, .payload = sent, .time_us = now_us, .stored = true};
}

static void step(uint16_t kind, uint32_t bytes) {
    evtest_event event = event_of(kind, bytes);
    (void)evtest_kit_step(&kit, &event);
}

static void fold(uint16_t kind, uint32_t bytes) {
    evtest_event event = event_of(kind, bytes);
    (void)evtest_kit_fold(&kit, &event);
}

static void person(uint32_t number) {
    uint32_t length = strlen(emails[number]) & UINT32_MAX;
    people_added added = {.person = number, .name_bytes = 1, .email_bytes = length & UINT16_MAX};
    memcpy(sent, &added, sizeof added);
    sent[sizeof added] = 'p';
    memcpy(sent + sizeof added + 1u, emails[number], length);
    fold(HOUSE_FOREIGN_PEOPLE_ADDED, sizeof added + 1u + length);
}

static uint8_t owner_email(uint32_t person, uint32_t place) {
    uint8_t length = strlen(emails[person]) & UINT8_MAX;
    memcpy(sent + place, emails[person], length);
    return length;
}

void export_owners(bool first, bool second) {
    people_owners_seeded seeded = {0};
    uint32_t people[2] = {first ? EXPORT_OWNER : EXPORT_SECOND, EXPORT_SECOND};
    uint32_t bytes = sizeof seeded;
    if (first) seeded.count++;
    if (second) seeded.count++;
    if (seeded.count > 0u) seeded.email_1_bytes = owner_email(people[0], bytes);
    bytes += seeded.email_1_bytes;
    if (seeded.count > 1u) seeded.email_2_bytes = owner_email(people[1], bytes);
    bytes += seeded.email_2_bytes;
    memcpy(sent, &seeded, sizeof seeded);
    step(HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, bytes);
}

void export_start(void) {
    ev_started started = {.starts = EXPORT_STARTS};
    memcpy(sent, &started, sizeof started);
    fold(EV_KIND_STARTED, sizeof started);
}

void export_case_open(uint32_t case_id) {
    cases_case_set event = {.case_id = case_id, .number = 2026001u + case_id % 900u, .editor = EXPORT_OWNER, .status = CASES_STATUS_OPEN,
                            .place = CASES_PLACE_INSIDE, .reason = CASES_REASON_LEGAL_EVIDENCE, .title_bytes = 1};
    memcpy(sent, &event, sizeof event);
    sent[sizeof event] = 't';
    fold(CASES_CASE_SET, sizeof event + 1u);
}

bool export_reset(void) {
    static bool opened;
    cases_access_set grant = {.case_id = EXPORT_CASE, .person = EXPORT_STAFF, .editor = EXPORT_OWNER, .level = CASES_LEVEL_CONTRIBUTE};
    if (!opened || evtest_kit_spoiled(&kit)) opened = start();
    if (!opened) return false;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    now_us = export_time_us;
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    for (uint32_t number = EXPORT_OWNER; number <= EXPORT_SECOND; number++) person(number);
    export_owners(true, true);
    export_start();
    export_case_open(EXPORT_CASE);
    memcpy(sent, &grant, sizeof grant);
    fold(CASES_ACCESS_SET, sizeof grant);
    return true;
}

void export_at(int64_t time_us) {
    now_us = time_us;
}

void export_call(const call_request *call, const char *arguments) {
    uint32_t length = strlen(arguments) & UINT32_MAX;
    call_request request = *call;
    request.args_bytes = length;
    memcpy(sent, &request, sizeof request);
    memcpy(sent + sizeof request, arguments, length);
    step(CASES_CALL_ASKED, sizeof request + length);
}

void export_ask(uint32_t case_id, uint32_t person_number) {
    char arguments[32];
    call_request call = {.ticket = {.conn = EXPORT_CONN, .person = person_number, .tool = CASES_TOOL_EXPORT, .caller = CALL_CALLER_PERSON},
                         .starts = EXPORT_STARTS, .address = {.system = 6, .slot = 2}};
    (void)snprintf(arguments, sizeof arguments, "{\"case\":%u}", (unsigned)case_id);
    export_call(&call, arguments);
}

uint32_t export_count(uint16_t kind) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t count = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (evtest_output(&kit.bench, index, &head, &payload) && head.kind == kind) count++;
    }
    return count;
}

static const unsigned char *find_output(uint16_t kind, uint32_t bytes) {
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (evtest_output(&kit.bench, index, &head, &payload) && head.kind == kind && head.len >= bytes) return payload;
    }
    return NULL;
}

bool export_output(uint16_t kind, void *fixed, uint32_t bytes) {
    const unsigned char *payload = find_output(kind, bytes);
    if (payload != NULL) memcpy(fixed, payload, bytes);
    return payload != NULL;
}

const char *export_reply(void) {
    const unsigned char *payload = find_output(CASES_CALL_REPLY, CALL_REPLY_BYTES);
    call_reply fixed = {0};
    core_buf_t text;
    (void)core_buf_init(&text, shown, sizeof shown);
    if (payload == NULL) return "";
    memcpy(&fixed, payload, sizeof fixed);
    (void)rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &text);
    return shown;
}

uint64_t export_stream(void) {
    export_write write = {0};
    return export_output(CASES_EXPORT_WRITE, &write, sizeof write) ? write.stream : 0u;
}

void export_written_as(uint64_t stream, uint8_t outcome) {
    export_written event = {.starts = EXPORT_STARTS, .stream = stream, .bytes = outcome == EXPORT_OK ? 900u : 0u, .outcome = outcome};
    memset(event.hash, 0xA0, sizeof event.hash);
    memcpy(event.hash, &stream, sizeof stream);
    memcpy(sent, &event, sizeof event);
    step(CASES_EXPORT_WRITTEN, sizeof event);
}

void export_ready(uint32_t case_id, uint32_t person_number) {
    export_ask(case_id, person_number);
    export_written_as(export_stream(), EXPORT_OK);
}

void export_erase(uint32_t target, uint8_t target_kind) {
    cases_erased event = {.target = target, .editor = EXPORT_OWNER, .target_kind = target_kind, .reason_bytes = 1};
    memcpy(sent, &event, sizeof event);
    sent[sizeof event] = 'r';
    step(CASES_ERASED, sizeof event + 1u);
}

void export_tick(int64_t time_us) {
    clock_tick event = {0};
    now_us = time_us;
    memcpy(sent, &event, sizeof event);
    step(CASES_CLOCK_TICK, sizeof event);
}

const cases_export_book *export_book(void) {
    return &export_state.book;
}

bool export_replay(void) {
    return evtest_kit_refold(&kit) == EVTEST_OK;
}
