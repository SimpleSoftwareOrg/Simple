#include "systems/house/cases/cases_gate/tests/cases_gate_bench.h"

#include <string.h>

#include "systems/house/cases/cases_export/cases_export.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum { AREA_BYTES = 1048576, JOURNAL_BYTES = 4194304, SENT_BYTES = 4096, EMAIL_OWNER_BYTES = 17 };

const int64_t gate_time_us = 1797000000000000;

const char *const gate_emails[7] = {"", "owner@example.com", "staff-a@example.com", "gone@example.com", "staff-b@example.com",
                                    "twin@example.com", "Twin@example.com"};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static cases_keep_state keep_state;
static cases_media_state media_state;
static cases_export_state export_state;
static cases_export_scratch scratch;
static house_roles_state roles_state;
static int64_t now_us;
static uint64_t next_conn;
static uint32_t taken_bytes;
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
    {CASES_UPLOAD_SENT, &upload_sent_entry},
    {CASES_ACCESS_SET, &cases_access_set_entry},
    {CASES_ERASED, &cases_erased_entry},
    {CASES_EXPORT_DROP, &export_drop_entry},
    {CASES_EXPORT_WRITTEN, &export_written_entry},
    {CASES_CALL_ASKED, &call_asked_entry},
    {CASES_CLOCK_TICK, &clock_tick_entry},
    {HOUSE_FOREIGN_PEOPLE_REMOVED, &people_removed_entry},
    {HOUSE_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry},
    {HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry},
};

static bool start(void) {
    evtest_config config = {.system_name = "house", .subsystem = &subsystem, .foreign = &house_foreign, .shared = shared,
                            .shared_count = 1, .module = "cases.gate", .area = area, .area_bytes = sizeof area, .scratch = &scratch,
                            .scratch_bytes = sizeof scratch, .system_number = 6};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_rc gate_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

static void person(uint32_t number) {
    uint32_t length = strlen(gate_emails[number]) & UINT32_MAX;
    people_added added = {.person = number, .name_bytes = 1, .email_bytes = length & UINT16_MAX};
    memcpy(sent, &added, sizeof added);
    sent[sizeof added] = 'p';
    memcpy(sent + sizeof added + 1u, gate_emails[number], length);
    (void)gate_fold(HOUSE_FOREIGN_PEOPLE_ADDED, sent, sizeof added + 1u + length);
}

static void open_case(uint32_t case_id) {
    cases_case_set event = {.case_id = case_id, .number = 2026001u + case_id, .editor = GATE_OWNER, .status = CASES_STATUS_OPEN,
                            .place = CASES_PLACE_INSIDE, .reason = CASES_REASON_LEGAL_EVIDENCE, .title_bytes = 1};
    memcpy(sent, &event, sizeof event);
    sent[sizeof event] = 't';
    (void)gate_fold(CASES_CASE_SET, sent, sizeof event + 1u);
}

static void seed(void) {
    people_owners_seeded seeded = {.count = 1, .email_1_bytes = EMAIL_OWNER_BYTES};
    people_removed removed = {.person = GATE_GONE};
    ev_started started = {.starts = GATE_STARTS};
    for (uint32_t number = GATE_OWNER; number <= GATE_TWIN_TOO; number++) person(number);
    memcpy(sent, &seeded, sizeof seeded);
    memcpy(sent + sizeof seeded, gate_emails[GATE_OWNER], EMAIL_OWNER_BYTES);
    (void)gate_fold(HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, sent, sizeof seeded + EMAIL_OWNER_BYTES);
    (void)gate_fold(HOUSE_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed);
    (void)gate_fold(EV_KIND_STARTED, &started, sizeof started);
    open_case(GATE_CASE);
    open_case(GATE_OTHER_CASE);
    gate_grant(GATE_CASE, GATE_STAFF, CASES_LEVEL_CONTRIBUTE, 0);
    gate_grant(GATE_CASE, GATE_VIEWER, CASES_LEVEL_VIEW, 0);
}

bool gate_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) opened = start();
    if (!opened) return false;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    now_us = gate_time_us;
    next_conn = 100;
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    seed();
    return true;
}

void gate_at(int64_t time_us) {
    now_us = time_us;
}

void gate_grant(uint32_t case_id, uint32_t person_number, uint8_t level, int32_t end_day) {
    cases_access_set event = {.case_id = case_id, .person = person_number, .editor = GATE_OWNER, .end_day = end_day, .level = level};
    gate_deliver(CASES_ACCESS_SET, &event, sizeof event);
}

void gate_erase(uint32_t case_id) {
    cases_erased event = {.target = case_id, .editor = GATE_OWNER, .target_kind = CASES_TARGET_CASE, .reason_bytes = 1};
    gate_deliver(CASES_ERASED, &event, sizeof event);
}

static void deliver(uint16_t kind, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = sent, .time_us = now_us, .stored = true};
    taken_bytes = bytes;
    (void)evtest_kit_step(&kit, &event);
}

void gate_deliver(uint16_t kind, const void *fixed, uint32_t bytes) {
    memcpy(sent, fixed, bytes);
    sent[bytes] = 'r';
    bytes += kind == CASES_ERASED ? 1u : 0u;
    deliver(kind, bytes);
}

uint64_t gate_permit(uint32_t media, uint32_t person_number) {
    upload_serve serve = {0};
    gate_ask(UPLOAD_ASK_GET, media, gate_emails[person_number]);
    if (!gate_output(CASES_UPLOAD_SERVE, &serve, sizeof serve)) return 0;
    return serve.conn;
}

void gate_send(const upload_asked *asked, const char *email) {
    uint32_t length = strlen(email) & UINT32_MAX;
    upload_asked event = *asked;
    event.conn = next_conn;
    event.email_bytes = length & UINT16_MAX;
    next_conn++;
    memcpy(sent, &event, sizeof event);
    memcpy(sent + sizeof event, email, length);
    deliver(CASES_UPLOAD_ASKED, sizeof event + length);
}

void gate_ask(uint8_t route, uint32_t number, const char *email) {
    upload_asked event = {.starts = GATE_STARTS, .number = number, .route = route};
    gate_send(&event, email);
}

void gate_open(uint32_t case_id, uint64_t bytes, uint8_t kind, const char *email) {
    upload_asked event = {.starts = GATE_STARTS, .bytes = bytes, .case_id = case_id, .route = UPLOAD_ASK_OPEN, .kind = kind,
                          .scope = UPLOAD_SCOPE_CASE};
    gate_send(&event, email);
}

void gate_finish(const upload_finished *finished) {
    memcpy(sent, finished, sizeof *finished);
    memset(sent + sizeof *finished, 'h', (size_t)finished->parts * CASES_HASH_BYTES);
    deliver(CASES_UPLOAD_FINISHED, sizeof *finished + (uint32_t)finished->parts * CASES_HASH_BYTES);
}

void gate_store(uint32_t upload, uint64_t bytes, uint8_t type, uint8_t outcome) {
    upload_finished event = {.starts = GATE_STARTS, .conn = next_conn, .bytes = bytes, .upload = upload, .outcome = outcome,
                             .parts = ((bytes + UPLOAD_PART_BYTES - 1u) / UPLOAD_PART_BYTES) & UINT8_MAX, .type = type};
    gate_finish(&event);
}

bool gate_output(uint16_t kind, void *fixed, uint32_t bytes) {
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != kind || head.len < bytes) continue;
        memcpy(fixed, payload, bytes);
        return true;
    }
    return false;
}

uint32_t gate_count(uint16_t kind) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t count = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (evtest_output(&kit.bench, index, &head, &payload) && head.kind == kind) count++;
    }
    return count;
}

uint32_t gate_status(void) {
    upload_answer answer = {0};
    return gate_output(CASES_UPLOAD_ANSWER, &answer, sizeof answer) ? answer.status : 0u;
}

uint32_t gate_why(void) {
    cases_media_seen seen = {0};
    return gate_output(CASES_MEDIA_SEEN, &seen, sizeof seen) ? seen.why : 0u;
}

uint32_t gate_upload(uint32_t person_number, uint64_t bytes) {
    cases_upload_opened opened = {0};
    gate_open(GATE_CASE, bytes, UPLOAD_KIND_IMAGE, gate_emails[person_number]);
    if (!gate_output(CASES_UPLOAD_OPENED, &opened, sizeof opened)) return 0;
    return opened.upload;
}

uint32_t gate_item(uint32_t person_number) {
    uint32_t upload = gate_upload(person_number, 5);
    gate_store(upload, 5, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK);
    if (gate_count(CASES_MEDIA_SET) != 1u) return 0;
    return upload;
}

const cases_media_desk *gate_desk(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "cases.desk", &bytes);
}

uint32_t gate_fate(void) {
    uint8_t hash[CASES_HASH_BYTES];
    uint32_t bytes = 0;
    memset(hash, 'h', sizeof hash);
    return cases_media_fate(evtest_state(&kit.bench, "cases.media", &bytes), hash);
}

bool gate_replay(void) {
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

static uint32_t record_bytes(uint32_t payload) {
    return EV_RECORD_EVENT_OVERHEAD + ((payload + 7u) & ~7u);
}

uint32_t gate_log_bytes(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t bytes = record_bytes(taken_bytes);
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (evtest_output(&kit.bench, index, &head, &payload)) bytes += record_bytes(head.len);
    }
    return bytes;
}

void gate_sent(uint64_t conn, uint64_t bytes) {
    upload_sent event = {.starts = GATE_STARTS, .conn = conn, .bytes = bytes, .media = 1};
    gate_deliver(CASES_UPLOAD_SENT, &event, sizeof event);
}
