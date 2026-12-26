#include "systems/posting/editorial/posting_setup/tests/posting_setup_bench.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/view/rows/rows.h"

static posting_setup_state setup_bench_owners_state;
static posting_ask_access setup_bench_access_state;
static rules_state setup_bench_rules_state;
static drafting_state setup_bench_drafting_state;
static schedule_state setup_bench_schedule_state;
static posting_content_state setup_bench_content_state;
static posts_state setup_bench_posts_state;
static week_batch_state setup_bench_week_state;

static _Alignas(16) unsigned char setup_bench_area[POSTING_SETUP_BENCH_AREA];
static _Alignas(16) unsigned char setup_bench_journal[POSTING_SETUP_BENCH_JOURNAL];
static _Alignas(16) unsigned char setup_bench_scratch[sizeof(posting_setup_scratch) * 2u];
static _Alignas(8) unsigned char setup_bench_sent[CALL_REQUEST_BYTES + CALL_ARGS_MAX];
static _Alignas(8) unsigned char setup_bench_evbuf[512];

static const ev_selector setup_stub_access_sel[] = {
    {.name = "editorial.posting_access", .bytes = sizeof(posting_ask_access)}};
static const ev_selector setup_stub_rules_sel[] = {
    {.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_selector setup_stub_draft_sel[] = {
    {.name = "editorial.drafting", .bytes = sizeof(drafting_state)}};
static const ev_selector setup_stub_sched_sel[] = {
    {.name = "editorial.schedule", .bytes = sizeof(schedule_state)}};
static const ev_selector setup_stub_posts_sel[] = {
    {.name = "editorial.posts", .bytes = sizeof(posts_state)}};
static const ev_selector setup_stub_week_sel[] = {
    {.name = "editorial.week_batch", .bytes = sizeof(week_batch_state)}};
static const ev_selector setup_stub_content_sel[] = {
    {.name = "posting.content", .bytes = sizeof(posting_content_state)}};

static const ev_module setup_stub_access = {
    .name = "editorial.posting_access", .selectors = setup_stub_access_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_ask_access)};
static const ev_module setup_stub_rules = {
    .name = "editorial.rules", .selectors = setup_stub_rules_sel, .selector_count = 1,
    .state_bytes = sizeof(rules_state)};
static const ev_module setup_stub_draft = {
    .name = "editorial.drafting", .selectors = setup_stub_draft_sel, .selector_count = 1,
    .state_bytes = sizeof(drafting_state)};
static const ev_module setup_stub_sched = {
    .name = "editorial.schedule", .selectors = setup_stub_sched_sel, .selector_count = 1,
    .state_bytes = sizeof(schedule_state)};
static const ev_module setup_stub_posts = {
    .name = "editorial.posts", .selectors = setup_stub_posts_sel, .selector_count = 1,
    .state_bytes = sizeof(posts_state)};
static const ev_module setup_stub_week = {
    .name = "editorial.week_batch", .selectors = setup_stub_week_sel, .selector_count = 1,
    .state_bytes = sizeof(week_batch_state)};
static const ev_module setup_stub_content = {
    .name = "posting.content", .selectors = setup_stub_content_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_content_state)};

static const ev_instance setup_bench_shared[] = {
    {.module = &setup_stub_content, .state = &setup_bench_content_state,
     .state_bytes = sizeof setup_bench_content_state},
};

static const ev_instance setup_bench_instances[] = {
    {.module = &posting_setup_module, .state = &setup_bench_owners_state,
     .state_bytes = sizeof setup_bench_owners_state},
    {.module = &setup_stub_access, .state = &setup_bench_access_state,
     .state_bytes = sizeof setup_bench_access_state},
    {.module = &setup_stub_rules, .state = &setup_bench_rules_state,
     .state_bytes = sizeof setup_bench_rules_state},
    {.module = &setup_stub_draft, .state = &setup_bench_drafting_state,
     .state_bytes = sizeof setup_bench_drafting_state},
    {.module = &setup_stub_sched, .state = &setup_bench_schedule_state,
     .state_bytes = sizeof setup_bench_schedule_state},
    {.module = &setup_stub_posts, .state = &setup_bench_posts_state,
     .state_bytes = sizeof setup_bench_posts_state},
    {.module = &setup_stub_week, .state = &setup_bench_week_state,
     .state_bytes = sizeof setup_bench_week_state},
};

static const ev_subsystem setup_bench_subsystem = {
    .name = "editorial", .catalog = &editorial_catalog, .instances = setup_bench_instances,
    .instance_count = sizeof setup_bench_instances / sizeof setup_bench_instances[0],
};

static const ev_kind_ref setup_bench_inputs[] = {
    {EDITORIAL_CALL_ASKED, &call_asked_entry},
    {EDITORIAL_SETUP_SHOW_WANTED, &editorial_setup_show_wanted_entry},
    {EDITORIAL_SETUP_AUDITED, &editorial_setup_audited_entry},
    {POSTING_FOREIGN_PEOPLE_ADDED, &people_added_entry},
    {POSTING_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry},
    {POSTING_FOREIGN_PEOPLE_REMOVED, &people_removed_entry},
    {POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry},
};

static bool posting_setup_bench_u8(size_t value, uint8_t *out) {
    if (value > UINT8_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool posting_setup_bench_u16(size_t value, uint16_t *out) {
    if (value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool posting_setup_bench_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static void posting_setup_bench_forget(void) {
    memset(&setup_bench_owners_state, 0, sizeof setup_bench_owners_state);
    posting_ask_init(&setup_bench_access_state);
    rules_state_init(&setup_bench_rules_state);
    drafting_init(&setup_bench_drafting_state);
    schedule_init(&setup_bench_schedule_state);
    week_batch_init(&setup_bench_week_state);
    memset(&setup_bench_content_state, 0, sizeof setup_bench_content_state);
    memset(&setup_bench_posts_state, 0, sizeof setup_bench_posts_state);
}

void posting_setup_bench_reset(posting_setup_bench *bench) {
    posting_setup_bench_forget();
    bench->kit.journal_used = 0;
    bench->kit.bench.next_seq = 1u;
    bench->kit.bench.outputs = 0;
    memset(setup_bench_area, 0, bench->kit.bench.output_bytes);
    bench->kit.bench.output_bytes = 0;
    bench->kit.spoiled = false;
    bench->reply_len = 0u;
    bench->reply_error = 0u;
    bench->has_reply = 0u;
    bench->has_blob = 0u;
    bench->blob_len = 0u;
    memset(bench->reply_text, 0, sizeof bench->reply_text);
    memset(bench->blob_data, 0, sizeof bench->blob_data);
}

bool posting_setup_bench_open(posting_setup_bench *bench) {
    evwire_report report;
    evtest_config cfg = {.system_name = "posting", .subsystem = &setup_bench_subsystem,
                         .shared = setup_bench_shared, .shared_count = 1u,
                         .module = "editorial.posting_setup", .area = setup_bench_area,
                         .area_bytes = sizeof setup_bench_area, .scratch = setup_bench_scratch,
                         .scratch_bytes = sizeof setup_bench_scratch, .system_number = 7u,
                         .foreign = &posting_foreign};
    evtest_kit_config extra = {.journal = setup_bench_journal, .journal_bytes = sizeof setup_bench_journal,
                               .step_bytes = POSTING_SETUP_BENCH_STEP, .inputs = setup_bench_inputs,
                               .input_count = sizeof setup_bench_inputs / sizeof setup_bench_inputs[0]};
    memset(bench, 0, sizeof *bench);
    posting_setup_bench_reset(bench);
    return evtest_kit_open(&bench->kit, &cfg, &extra, &report) == EVTEST_OK;
}

posting_setup_state *posting_setup_bench_owners(void) { return &setup_bench_owners_state; }
posting_ask_access *posting_setup_bench_access(void) { return &setup_bench_access_state; }
rules_state *posting_setup_bench_rules(void) { return &setup_bench_rules_state; }
drafting_state *posting_setup_bench_drafting(void) { return &setup_bench_drafting_state; }
schedule_state *posting_setup_bench_schedule(void) { return &setup_bench_schedule_state; }
posts_state *posting_setup_bench_posts(void) { return &setup_bench_posts_state; }
posting_content_state *posting_setup_bench_content(void) { return &setup_bench_content_state; }

evtest_rc posting_setup_bench_step(posting_setup_bench *bench, const posting_setup_bench_ev *item) {
    evtest_event event = {.kind = item->kind, .len = item->len, .payload = item->payload, .time_us = item->time_us};
    if (bench->kit.journal_used + POSTING_SETUP_BENCH_STEP > sizeof setup_bench_journal) bench->kit.journal_used = 0;
    return evtest_kit_step(&bench->kit, &event);
}

evtest_rc posting_setup_bench_add_person(posting_setup_bench *bench, uint32_t person, const char *name,
                                         const char *email) {
    people_added event = {.person = person};
    size_t name_len = name != NULL ? strlen(name) : 0u;
    size_t email_len = email != NULL ? strlen(email) : 0u;
    uint32_t total = 0u;
    posting_setup_bench_ev item;
    if (!posting_setup_bench_u16(name_len, &event.name_bytes) ||
        !posting_setup_bench_u16(email_len, &event.email_bytes) ||
        !posting_setup_bench_u32(sizeof event + name_len + email_len, &total) || total > sizeof setup_bench_evbuf) {
        return EVTEST_ARG;
    }
    memcpy(setup_bench_evbuf, &event, sizeof event);
    if (name_len > 0u) memcpy(setup_bench_evbuf + sizeof event, name, name_len);
    if (email_len > 0u) memcpy(setup_bench_evbuf + sizeof event + name_len, email, email_len);
    item = (posting_setup_bench_ev){.kind = POSTING_FOREIGN_PEOPLE_ADDED, .len = total,
                                    .payload = setup_bench_evbuf, .time_us = 100};
    return posting_setup_bench_step(bench, &item);
}

evtest_rc posting_setup_bench_set_email(posting_setup_bench *bench, uint32_t person, const char *email,
                                        int64_t time_us) {
    people_email_set event = {.person = person};
    size_t email_len = email != NULL ? strlen(email) : 0u;
    uint32_t total = 0u;
    posting_setup_bench_ev item;
    if (!posting_setup_bench_u16(email_len, &event.email_bytes) ||
        !posting_setup_bench_u32(sizeof event + email_len, &total) || total > sizeof setup_bench_evbuf) {
        return EVTEST_ARG;
    }
    memcpy(setup_bench_evbuf, &event, sizeof event);
    if (email_len > 0u) memcpy(setup_bench_evbuf + sizeof event, email, email_len);
    item = (posting_setup_bench_ev){.kind = POSTING_FOREIGN_PEOPLE_EMAIL_SET, .len = total,
                                    .payload = setup_bench_evbuf, .time_us = time_us};
    return posting_setup_bench_step(bench, &item);
}

evtest_rc posting_setup_bench_remove_person(posting_setup_bench *bench, uint32_t person, int64_t time_us) {
    people_removed event = {.person = person};
    posting_setup_bench_ev item = {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .len = sizeof event,
                                   .payload = &event, .time_us = time_us};
    return posting_setup_bench_step(bench, &item);
}

static bool posting_setup_bench_pack_owners(const char *const *emails, uint8_t count, uint32_t *total_out) {
    people_owners_seeded event = {.count = count};
    uint8_t lens[4] = {0u, 0u, 0u, 0u};
    size_t offset = sizeof event;
    if (count > 4u) return false;
    for (uint8_t idx = 0u; idx < count; idx++) {
        size_t len = strlen(emails[idx]);
        if (!posting_setup_bench_u8(len, &lens[idx]) || offset + len > sizeof setup_bench_evbuf) return false;
        memcpy(setup_bench_evbuf + offset, emails[idx], len);
        offset += len;
    }
    event.email_1_bytes = lens[0]; event.email_2_bytes = lens[1];
    event.email_3_bytes = lens[2]; event.email_4_bytes = lens[3];
    memcpy(setup_bench_evbuf, &event, sizeof event);
    return posting_setup_bench_u32(offset, total_out);
}

evtest_rc posting_setup_bench_seed_owners(posting_setup_bench *bench, const char *const *emails, uint8_t count,
                                          int64_t time_us) {
    uint32_t total = 0u;
    posting_setup_bench_ev item;
    if (!posting_setup_bench_pack_owners(emails, count, &total)) return EVTEST_ARG;
    item = (posting_setup_bench_ev){.kind = POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, .len = total,
                                    .payload = setup_bench_evbuf, .time_us = time_us};
    return posting_setup_bench_step(bench, &item);
}

evtest_rc posting_setup_bench_ask_raw(posting_setup_bench *bench, const call_request *req,
                                      const unsigned char *tail, uint32_t tail_len) {
    uint32_t safe = tail_len <= CALL_ARGS_MAX ? tail_len : CALL_ARGS_MAX;
    uint32_t req_len = 0u;
    posting_setup_bench_ev item;
    evtest_rc rc_val;
    if (!posting_setup_bench_u32(sizeof *req, &req_len)) return EVTEST_ARG;
    memcpy(setup_bench_sent, req, req_len);
    if (safe > 0u && tail != NULL) memcpy(setup_bench_sent + req_len, tail, safe);
    item = (posting_setup_bench_ev){.kind = EDITORIAL_CALL_ASKED, .len = req_len + safe,
                                    .payload = setup_bench_sent,
                                    .time_us = (int64_t)POSTING_SETUP_BENCH_START_UTC * 1000000};
    rc_val = posting_setup_bench_step(bench, &item);
    posting_setup_bench_capture(bench);
    return rc_val;
}

evtest_rc posting_setup_bench_ask(posting_setup_bench *bench, const posting_setup_bench_call *call) {
    size_t len = call->args != NULL ? strlen(call->args) : 0u;
    uint32_t args_bytes = 0u;
    call_request req;
    if (!posting_setup_bench_u32(len <= CALL_ARGS_MAX ? len : CALL_ARGS_MAX, &args_bytes)) return EVTEST_ARG;
    req = (call_request){.ticket = {.conn = call->conn != 0u ? call->conn : 11u, .person = call->person,
                                    .tool = call->tool, .caller = call->caller},
                         .starts = 100u, .address = {.system = 7u, .slot = EDITORIAL_SCOPE},
                         .args_bytes = args_bytes};
    return posting_setup_bench_ask_raw(bench, &req, (const unsigned char *)call->args, args_bytes);
}

evtest_rc posting_setup_bench_run_show_handoff(posting_setup_bench *bench) {
    ev_head head;
    const unsigned char *payload = NULL;
    editorial_setup_show_wanted req;
    posting_setup_bench_ev item;
    evtest_rc rc_val;
    if (!posting_setup_bench_first(bench, EDITORIAL_SETUP_SHOW_WANTED, &head, &payload) || head.len != sizeof req) {
        return EVTEST_ARG;
    }
    memcpy(&req, payload, sizeof req);
    item = (posting_setup_bench_ev){.kind = EDITORIAL_SETUP_SHOW_WANTED, .len = sizeof req, .payload = &req,
                                    .time_us = (int64_t)POSTING_SETUP_BENCH_START_UTC * 1000000};
    rc_val = posting_setup_bench_step(bench, &item);
    posting_setup_bench_capture(bench);
    return rc_val;
}

uint32_t posting_setup_bench_count(const posting_setup_bench *bench, uint16_t kind) {
    uint32_t total = 0u;
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0u; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench->kit.bench, idx, &head, &payload) && head.kind == kind) total += 1u;
    }
    return total;
}

bool posting_setup_bench_first(const posting_setup_bench *bench, uint16_t kind, ev_head *head_out,
                               const unsigned char **payload_out) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (evtest_output(&bench->kit.bench, idx, head_out, payload_out) && head_out->kind == kind) return true;
    }
    return false;
}

bool posting_setup_bench_audit(const posting_setup_bench *bench, editorial_setup_audited *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!posting_setup_bench_first(bench, EDITORIAL_SETUP_AUDITED, &head, &payload) || head.len != sizeof *out) {
        return false;
    }
    memcpy(out, payload, sizeof *out);
    return true;
}

static void posting_setup_bench_capture_reply(posting_setup_bench *bench, const ev_head *head,
                                              const unsigned char *payload) {
    call_reply fixed;
    uint32_t fixed_len = 0u;
    uint32_t tail_len;
    if (!posting_setup_bench_u32(sizeof fixed, &fixed_len) || head->len < fixed_len) return;
    memcpy(&fixed, payload, fixed_len);
    tail_len = head->len - fixed_len;
    bench->has_reply = 1u;
    bench->reply_error = fixed.is_error;
    memset(bench->reply_text, 0, sizeof bench->reply_text);
    if (tail_len > 0u && tail_len < sizeof bench->reply_text) {
        core_buf_t rendered;
        (void)core_buf_init(&rendered, bench->reply_text, sizeof bench->reply_text);
        if (rows_render(payload + fixed_len, tail_len, &rendered) == ROWS_RENDERED) {
            (void)posting_setup_bench_u32(core_buf_len(&rendered), &bench->reply_len);
        }
    }
}

static void posting_setup_bench_capture_blob(posting_setup_bench *bench, const ev_head *head,
                                             const unsigned char *payload) {
    io_blob_part part;
    uint32_t part_len = 0u;
    uint32_t data_len;
    if (!posting_setup_bench_u32(sizeof part, &part_len) || head->len < part_len) return;
    memcpy(&part, payload, part_len);
    data_len = head->len - part_len;
    if (data_len == part.bytes && data_len <= sizeof bench->blob_data) {
        memcpy(bench->blob_data, payload + part_len, data_len);
        bench->blob_len = data_len;
        bench->has_blob = 1u;
    }
}

void posting_setup_bench_capture(posting_setup_bench *bench) {
    ev_head head;
    const unsigned char *payload = NULL;
    bench->has_reply = 0u;
    bench->has_blob = 0u;
    bench->reply_len = 0u;
    bench->blob_len = 0u;
    memset(bench->reply_text, 0, sizeof bench->reply_text);
    if (posting_setup_bench_first(bench, EDITORIAL_CALL_REPLY, &head, &payload)) {
        posting_setup_bench_capture_reply(bench, &head, payload);
    }
    if (posting_setup_bench_first(bench, EDITORIAL_IO_BLOB_PART, &head, &payload)) {
        posting_setup_bench_capture_blob(bench, &head, payload);
    }
}

bool posting_setup_bench_records_valid(const posting_setup_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0u; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) return false;
        if (evcat_entry(&editorial_catalog, head.kind) == NULL) return false;
    }
    return true;
}
