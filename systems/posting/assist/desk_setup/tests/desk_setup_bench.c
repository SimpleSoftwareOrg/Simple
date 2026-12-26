#include "systems/posting/assist/desk_setup/tests/desk_setup_bench.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/view/rows/rows.h"

static desk_setup_state desk_bench_owners_state;
static desk_ask_state desk_bench_ask_state;
static desk_jobs_state desk_bench_jobs_state;

static _Alignas(16) unsigned char desk_bench_area[DESK_SETUP_BENCH_AREA];
static _Alignas(16) unsigned char desk_bench_journal[DESK_SETUP_BENCH_JOURNAL];
static _Alignas(16) unsigned char desk_bench_scratch[sizeof(desk_setup_scratch) * 2u];
static _Alignas(8) unsigned char desk_bench_sent[CALL_REQUEST_BYTES + CALL_ARGS_MAX];
static _Alignas(8) unsigned char desk_bench_evbuf[512];
static desk_setup_state desk_setup_audit_saved_owners;
static desk_ask_state desk_setup_audit_saved_ask;
static desk_jobs_state desk_setup_audit_saved_jobs;

static const ev_selector desk_stub_ask_sel[] = {{.name = "assist.desk_ask", .bytes = sizeof(desk_ask_state)}};
static const ev_selector desk_stub_jobs_sel[] = {{.name = "assist.desk_jobs", .bytes = sizeof(desk_jobs_state)}};

static const ev_module desk_stub_ask = {
    .name = "assist.desk_ask", .selectors = desk_stub_ask_sel, .selector_count = 1,
    .state_bytes = sizeof(desk_ask_state)};
static const ev_module desk_stub_jobs = {
    .name = "assist.desk_jobs", .selectors = desk_stub_jobs_sel, .selector_count = 1,
    .state_bytes = sizeof(desk_jobs_state)};

static const ev_instance desk_bench_instances[] = {
    {.module = &desk_setup_module, .state = &desk_bench_owners_state,
     .state_bytes = sizeof desk_bench_owners_state},
    {.module = &desk_stub_ask, .state = &desk_bench_ask_state, .state_bytes = sizeof desk_bench_ask_state},
    {.module = &desk_stub_jobs, .state = &desk_bench_jobs_state, .state_bytes = sizeof desk_bench_jobs_state},
};

static const ev_subsystem desk_bench_subsystem = {
    .name = "assist", .catalog = &assist_catalog, .instances = desk_bench_instances,
    .instance_count = sizeof desk_bench_instances / sizeof desk_bench_instances[0],
};

static const ev_kind_ref desk_bench_inputs[] = {
    {ASSIST_CALL_ASKED, &call_asked_entry},
    {ASSIST_SETUP_AUDITED, &assist_setup_audited_entry},
    {POSTING_FOREIGN_PEOPLE_ADDED, &people_added_entry},
    {POSTING_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry},
    {POSTING_FOREIGN_PEOPLE_REMOVED, &people_removed_entry},
    {POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry},
};

static bool desk_setup_bench_u8(size_t value, uint8_t *out) {
    if (value > UINT8_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool desk_setup_bench_u16(size_t value, uint16_t *out) {
    if (value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool desk_setup_bench_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

void desk_setup_bench_reset(desk_setup_bench *bench) {
    memset(&desk_bench_owners_state, 0, sizeof desk_bench_owners_state);
    desk_ask_init(&desk_bench_ask_state);
    desk_jobs_init(&desk_bench_jobs_state);
    bench->kit.journal_used = 0;
    bench->kit.bench.next_seq = 1u;
    bench->kit.bench.outputs = 0;
    memset(desk_bench_area, 0, bench->kit.bench.output_bytes);
    bench->kit.bench.output_bytes = 0;
    bench->kit.spoiled = false;
    bench->has_reply = 0u;
    bench->reply_error = 0u;
    bench->reply_len = 0u;
    memset(bench->reply_text, 0, sizeof bench->reply_text);
}

bool desk_setup_bench_open(desk_setup_bench *bench) {
    evwire_report report;
    evtest_config cfg = {.system_name = "posting", .subsystem = &desk_bench_subsystem,
                         .module = "assist.desk_setup", .area = desk_bench_area,
                         .area_bytes = sizeof desk_bench_area, .scratch = desk_bench_scratch,
                         .scratch_bytes = sizeof desk_bench_scratch, .system_number = 7u,
                         .foreign = &posting_foreign};
    evtest_kit_config extra = {.journal = desk_bench_journal, .journal_bytes = sizeof desk_bench_journal,
                               .step_bytes = DESK_SETUP_BENCH_STEP, .inputs = desk_bench_inputs,
                               .input_count = sizeof desk_bench_inputs / sizeof desk_bench_inputs[0]};
    memset(bench, 0, sizeof *bench);
    desk_setup_bench_reset(bench);
    return evtest_kit_open(&bench->kit, &cfg, &extra, &report) == EVTEST_OK;
}

desk_setup_state *desk_setup_bench_owners(void) { return &desk_bench_owners_state; }
desk_ask_state *desk_setup_bench_ask_state(void) { return &desk_bench_ask_state; }
desk_jobs_state *desk_setup_bench_jobs(void) { return &desk_bench_jobs_state; }

evtest_rc desk_setup_bench_step(desk_setup_bench *bench, const desk_setup_bench_ev *spec) {
    evtest_event event = {.kind = spec->kind, .len = spec->len, .payload = spec->payload, .time_us = spec->time_us};
    if (bench->kit.journal_used + DESK_SETUP_BENCH_STEP > sizeof desk_bench_journal) bench->kit.journal_used = 0;
    return evtest_kit_step(&bench->kit, &event);
}

evtest_rc desk_setup_bench_add_person(desk_setup_bench *bench, uint32_t person, const char *name,
                                      const char *email) {
    people_added event = {.person = person};
    size_t name_len = name != NULL ? strlen(name) : 0u;
    size_t email_len = email != NULL ? strlen(email) : 0u;
    uint32_t total = 0u;
    desk_setup_bench_ev spec;
    if (!desk_setup_bench_u16(name_len, &event.name_bytes) ||
        !desk_setup_bench_u16(email_len, &event.email_bytes) ||
        !desk_setup_bench_u32(sizeof event + name_len + email_len, &total) || total > sizeof desk_bench_evbuf) {
        return EVTEST_ARG;
    }
    memcpy(desk_bench_evbuf, &event, sizeof event);
    if (name_len > 0u) memcpy(desk_bench_evbuf + sizeof event, name, name_len);
    if (email_len > 0u) memcpy(desk_bench_evbuf + sizeof event + name_len, email, email_len);
    spec = (desk_setup_bench_ev){.kind = POSTING_FOREIGN_PEOPLE_ADDED, .len = total,
                                 .payload = desk_bench_evbuf, .time_us = 100};
    return desk_setup_bench_step(bench, &spec);
}

evtest_rc desk_setup_bench_remove_person(desk_setup_bench *bench, uint32_t person, int64_t time_us) {
    people_removed event = {.person = person};
    desk_setup_bench_ev spec = {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .len = sizeof event,
                                .payload = &event, .time_us = time_us};
    return desk_setup_bench_step(bench, &spec);
}

static bool desk_setup_bench_pack_owners(const char *const *emails, uint8_t count, uint32_t *total_out) {
    people_owners_seeded event = {.count = count};
    uint8_t lens[4] = {0u, 0u, 0u, 0u};
    size_t offset = sizeof event;
    if (count > 4u) return false;
    for (uint8_t idx = 0u; idx < count; idx++) {
        size_t len = strlen(emails[idx]);
        if (!desk_setup_bench_u8(len, &lens[idx]) || offset + len > sizeof desk_bench_evbuf) return false;
        memcpy(desk_bench_evbuf + offset, emails[idx], len);
        offset += len;
    }
    event.email_1_bytes = lens[0]; event.email_2_bytes = lens[1];
    event.email_3_bytes = lens[2]; event.email_4_bytes = lens[3];
    memcpy(desk_bench_evbuf, &event, sizeof event);
    return desk_setup_bench_u32(offset, total_out);
}

evtest_rc desk_setup_bench_seed_owners(desk_setup_bench *bench, const char *const *emails, uint8_t count,
                                       int64_t time_us) {
    uint32_t total = 0u;
    desk_setup_bench_ev spec;
    if (!desk_setup_bench_pack_owners(emails, count, &total)) return EVTEST_ARG;
    spec = (desk_setup_bench_ev){.kind = POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, .len = total,
                                 .payload = desk_bench_evbuf, .time_us = time_us};
    return desk_setup_bench_step(bench, &spec);
}

static void desk_setup_bench_capture(desk_setup_bench *bench) {
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    uint32_t tail_len = 0u, fixed_len = 0u;
    core_buf_t rendered;
    bench->has_reply = 0u; bench->reply_len = 0u;
    memset(bench->reply_text, 0, sizeof bench->reply_text);
    if (!desk_setup_bench_first(bench, ASSIST_CALL_REPLY, &head, &payload) || head.len < sizeof fixed) return;
    memcpy(&fixed, payload, sizeof fixed);
    (void)desk_setup_bench_u32(sizeof fixed, &fixed_len);
    tail_len = head.len - fixed_len;
    bench->has_reply = 1u; bench->reply_error = fixed.is_error;
    if (tail_len == 0u || tail_len >= sizeof bench->reply_text) return;
    (void)core_buf_init(&rendered, bench->reply_text, sizeof bench->reply_text);
    if (rows_render(payload + fixed_len, tail_len, &rendered) == ROWS_RENDERED) {
        (void)desk_setup_bench_u32(core_buf_len(&rendered), &bench->reply_len);
    }
}

evtest_rc desk_setup_bench_ask_raw(desk_setup_bench *bench, const call_request *req,
                                   const unsigned char *tail, uint32_t tail_len) {
    uint32_t safe = tail_len <= CALL_ARGS_MAX ? tail_len : CALL_ARGS_MAX;
    uint32_t req_len = 0u;
    desk_setup_bench_ev spec;
    evtest_rc rc_val;
    if (!desk_setup_bench_u32(sizeof *req, &req_len)) return EVTEST_ARG;
    memcpy(desk_bench_sent, req, req_len);
    if (safe > 0u && tail != NULL) memcpy(desk_bench_sent + req_len, tail, safe);
    spec = (desk_setup_bench_ev){.kind = ASSIST_CALL_ASKED, .len = req_len + safe,
                                 .payload = desk_bench_sent, .time_us = (int64_t)DESK_SETUP_BENCH_START_UTC * 1000000};
    rc_val = desk_setup_bench_step(bench, &spec);
    desk_setup_bench_capture(bench);
    return rc_val;
}

evtest_rc desk_setup_bench_ask(desk_setup_bench *bench, const desk_setup_bench_call *call) {
    size_t len = call->args != NULL ? strlen(call->args) : 0u;
    uint32_t args_bytes = 0u;
    call_request req;
    if (!desk_setup_bench_u32(len <= CALL_ARGS_MAX ? len : CALL_ARGS_MAX, &args_bytes)) return EVTEST_ARG;
    req = (call_request){.ticket = {.conn = call->conn != 0u ? call->conn : 11u, .person = call->person,
                                    .tool = call->tool, .caller = call->caller},
                         .starts = 100u, .address = {.system = 7u, .slot = ASSIST_SCOPE},
                         .args_bytes = args_bytes};
    return desk_setup_bench_ask_raw(bench, &req, (const unsigned char *)call->args, args_bytes);
}

uint32_t desk_setup_bench_count(const desk_setup_bench *bench, uint16_t kind) {
    uint32_t total = 0u;
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0u; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench->kit.bench, idx, &head, &payload) && head.kind == kind) total += 1u;
    }
    return total;
}

bool desk_setup_bench_first(const desk_setup_bench *bench, uint16_t kind, ev_head *head_out,
                            const unsigned char **payload_out) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (evtest_output(&bench->kit.bench, idx, head_out, payload_out) && head_out->kind == kind) return true;
    }
    return false;
}

bool desk_setup_bench_audit(const desk_setup_bench *bench, assist_setup_audited *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!desk_setup_bench_first(bench, ASSIST_SETUP_AUDITED, &head, &payload) || head.len != sizeof *out) {
        return false;
    }
    memcpy(out, payload, sizeof *out);
    return true;
}

bool desk_setup_bench_records_valid(const desk_setup_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0u; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) return false;
        if (evcat_entry(&assist_catalog, head.kind) == NULL) return false;
    }
    return true;
}

bool desk_setup_audit_open_seeded(desk_setup_bench *bench, const char *person_email, const char *owner_email) {
    const char *owners[1];
    if (person_email == NULL || owner_email == NULL) return false;
    if (!desk_setup_bench_open(bench)) return false;
    if (desk_setup_bench_add_person(bench, 1u, "Owner", person_email) != EVTEST_OK) return false;
    owners[0] = owner_email;
    return desk_setup_bench_seed_owners(bench, owners, 1u, 100) == EVTEST_OK;
}

evtest_rc desk_setup_audit_ask_call(desk_setup_bench *bench, uint16_t tool, const char *args) {
    desk_setup_bench_call call = {.tool = tool, .caller = 1u, .person = 1u, .args = args};
    return desk_setup_bench_ask(bench, &call);
}

evtest_rc desk_setup_audit_ask_stored(desk_setup_bench *bench, const call_request *req,
                                       const unsigned char *tail, uint32_t tail_len) {
    uint32_t safe = tail_len <= CALL_ARGS_MAX ? tail_len : CALL_ARGS_MAX;
    uint32_t req_len = 0u;
    evtest_event event;
    evtest_rc status;
    if (!desk_setup_bench_u32(sizeof *req, &req_len)) return EVTEST_ARG;
    memcpy(desk_bench_sent, req, req_len);
    if (safe > 0u && tail != NULL) memcpy(desk_bench_sent + req_len, tail, safe);
    event = (evtest_event){.kind = ASSIST_CALL_ASKED, .len = req_len + safe, .payload = desk_bench_sent,
                           .time_us = (int64_t)DESK_SETUP_BENCH_START_UTC * 1000000, .stored = true};
    status = evtest_kit_step(&bench->kit, &event);
    desk_setup_bench_capture(bench);
    return status;
}

void desk_setup_audit_mark_state(void) {
    memcpy(&desk_setup_audit_saved_owners, &desk_bench_owners_state, sizeof desk_bench_owners_state);
    memcpy(&desk_setup_audit_saved_ask, &desk_bench_ask_state, sizeof desk_bench_ask_state);
    memcpy(&desk_setup_audit_saved_jobs, &desk_bench_jobs_state, sizeof desk_bench_jobs_state);
}

bool desk_setup_audit_state_same(void) {
    if (memcmp(&desk_setup_audit_saved_owners, &desk_bench_owners_state,
               offsetof(desk_setup_state, audit_head)) != 0) {
        return false;
    }
    if (memcmp(&desk_setup_audit_saved_ask, &desk_bench_ask_state, sizeof desk_bench_ask_state) != 0) return false;
    return memcmp(&desk_setup_audit_saved_jobs, &desk_bench_jobs_state, sizeof desk_bench_jobs_state) == 0;
}

uint32_t desk_setup_audit_output_total(const desk_setup_bench *bench) {
    return evtest_output_count(&bench->kit.bench);
}
