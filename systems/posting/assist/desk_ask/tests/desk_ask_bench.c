#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_state desk_ask_bench_own_storage;
static desk_jobs_state desk_ask_bench_jobs_storage;
static posting_content_state desk_ask_bench_content_storage;
static _Alignas(16) unsigned char desk_ask_bench_area[DESK_ASK_BENCH_AREA];
static _Alignas(16) unsigned char desk_ask_bench_journal[DESK_ASK_BENCH_JOURNAL];
static _Alignas(16) unsigned char desk_ask_bench_scratch[sizeof(desk_ask_scratch) + 4096];
static _Alignas(8) unsigned char desk_ask_bench_packet[CALL_REQUEST_BYTES + CALL_ARGS_MAX];

static const ev_selector desk_ask_stub_jobs_sel[] = {
    {.name = "assist.desk_jobs", .bytes = sizeof(desk_jobs_state)}};
static const ev_selector desk_ask_stub_content_sel[] = {
    {.name = "posting.content", .bytes = sizeof(posting_content_state)}};

static const ev_module desk_ask_stub_jobs = {
    .name = "assist.desk_jobs", .selectors = desk_ask_stub_jobs_sel, .selector_count = 1,
    .state_bytes = sizeof(desk_jobs_state)};
static const ev_module desk_ask_stub_content = {
    .name = "posting.content", .selectors = desk_ask_stub_content_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_content_state)};

static const ev_instance desk_ask_bench_shared[] = {
    {.module = &desk_ask_stub_content, .state = &desk_ask_bench_content_storage,
     .state_bytes = sizeof desk_ask_bench_content_storage},
};

static const ev_instance desk_ask_bench_instances[] = {
    {.module = &desk_ask_module, .state = &desk_ask_bench_own_storage,
     .state_bytes = sizeof desk_ask_bench_own_storage},
    {.module = &desk_ask_stub_jobs, .state = &desk_ask_bench_jobs_storage,
     .state_bytes = sizeof desk_ask_bench_jobs_storage},
};

static const ev_subsystem desk_ask_bench_subsystem = {
    .name = "assist", .catalog = &assist_catalog, .instances = desk_ask_bench_instances,
    .instance_count = sizeof desk_ask_bench_instances / sizeof desk_ask_bench_instances[0],
};

static const ev_kind_ref desk_ask_bench_inputs[] = {
    {ASSIST_CALL_ASKED, &call_asked_entry},
    {ASSIST_CLOCK_TICK, &clock_tick_entry},
    {ASSIST_DESK_CALLER_SET, &assist_desk_caller_set_entry},
    {ASSIST_DESK_SITE_SET, &assist_desk_site_set_entry},
    {ASSIST_DESK_LEASE_MINUTES_SET, &assist_desk_lease_minutes_set_entry},
    {ASSIST_JOB_CLAIMED, &assist_job_claimed_entry},
    {ASSIST_LEASE_RENEWED, &assist_lease_renewed_entry},
    {ASSIST_LEASE_EXPIRED, &assist_lease_expired_entry},
    {ASSIST_JOB_REPORTED, &assist_job_reported_entry},
};

void desk_ask_bench_reset_facts(desk_ask_bench *bench) {
    desk_ask_init(&desk_ask_bench_own_storage);
    desk_jobs_init(&desk_ask_bench_jobs_storage);
    memset(&desk_ask_bench_content_storage, 0, sizeof desk_ask_bench_content_storage);
    memset(desk_ask_bench_area, 0, sizeof desk_ask_bench_area);
    bench->kit.journal_used = 0;
    bench->kit.bench.next_seq = 1u;
    bench->kit.bench.outputs = 0;
    bench->kit.bench.output_bytes = 0;
    bench->kit.spoiled = false;
    bench->has_reply = 0;
    bench->reply_error = 0;
    bench->reply_text[0] = '\0';
}

bool desk_ask_bench_open(desk_ask_bench *bench) {
    evwire_report report;
    evtest_config cfg = {.system_name = "posting", .subsystem = &desk_ask_bench_subsystem,
                         .shared = desk_ask_bench_shared, .shared_count = 1,
                         .module = "assist.desk_ask", .area = desk_ask_bench_area,
                         .area_bytes = sizeof desk_ask_bench_area, .scratch = desk_ask_bench_scratch,
                         .scratch_bytes = sizeof desk_ask_bench_scratch, .system_number = 7u};
    evtest_kit_config extra = {.journal = desk_ask_bench_journal, .journal_bytes = sizeof desk_ask_bench_journal,
                               .step_bytes = DESK_ASK_BENCH_STEP, .inputs = desk_ask_bench_inputs,
                               .input_count = sizeof desk_ask_bench_inputs / sizeof desk_ask_bench_inputs[0]};
    memset(bench, 0, sizeof *bench);
    desk_ask_bench_reset_facts(bench);
    return evtest_kit_open(&bench->kit, &cfg, &extra, &report) == EVTEST_OK;
}

desk_ask_state *desk_ask_bench_state(void) { return &desk_ask_bench_own_storage; }
desk_jobs_state *desk_ask_bench_jobs(void) { return &desk_ask_bench_jobs_storage; }
posting_content_state *desk_ask_bench_content(void) { return &desk_ask_bench_content_storage; }

void desk_ask_bench_id(uint8_t out[ASSIST_ID_BYTES], uint8_t tag, uint32_t num) {
    uint32_t low = num & 0xFFu;
    uint8_t byte = 0;
    memset(out, 0, ASSIST_ID_BYTES);
    memcpy(&byte, &low, sizeof byte);
    out[0] = tag;
    out[15] = byte;
}

void desk_ask_bench_hex(const uint8_t *bytes, size_t len, char *out) {
    static const char digits[16] = "0123456789abcdef";
    for (size_t idx = 0; idx < len; idx++) {
        out[idx * 2u] = digits[(bytes[idx] >> 4) & 0x0Fu];
        out[idx * 2u + 1u] = digits[bytes[idx] & 0x0Fu];
    }
    out[len * 2u] = '\0';
}

void desk_ask_bench_fill(uint8_t *bytes, size_t len, uint8_t value) {
    memset(bytes, value, len);
}

static bool desk_ask_bench_first(const desk_ask_bench *bench, uint16_t kind, ev_head *out_head,
                                 const unsigned char **out_payload) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0; idx < count; idx++) {
        if (evtest_output(&bench->kit.bench, idx, out_head, out_payload) && out_head->kind == kind) return true;
    }
    return false;
}

static void desk_ask_bench_capture_reply(desk_ask_bench *bench) {
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply reply;
    core_buf_t out_buf;
    bench->has_reply = 0;
    bench->reply_error = 0;
    bench->reply_text[0] = '\0';
    if (!desk_ask_bench_first(bench, ASSIST_CALL_REPLY, &head, &payload)) return;
    if (head.len < CALL_REPLY_BYTES) return;
    memcpy(&reply, payload, sizeof reply);
    bench->has_reply = 1u;
    bench->reply_error = reply.is_error;
    (void)core_buf_init(&out_buf, bench->reply_text, sizeof bench->reply_text - 1u);
    if (rows_render(payload + CALL_REPLY_BYTES, head.len - CALL_REPLY_BYTES, &out_buf) == ROWS_RENDERED) {
        bench->reply_text[out_buf.len] = '\0';
    }
}

static void desk_ask_bench_sync_jobs(const desk_ask_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) continue;
        if (head.kind == ASSIST_JOB_CLAIMED || head.kind == ASSIST_LEASE_EXPIRED ||
            head.kind == ASSIST_JOB_REPORTED) {
            (void)desk_jobs_fold(&desk_ask_bench_jobs_storage, &head, payload);
        }
    }
}

static uint16_t desk_ask_bench_u16(size_t value) {
    uint16_t out = 0;
    size_t bounded = value > UINT16_MAX ? UINT16_MAX : value;
    memcpy(&out, &bounded, sizeof out);
    return out;
}

static uint32_t desk_ask_bench_u32(size_t value) {
    uint32_t out = 0;
    size_t bounded = value > UINT32_MAX ? UINT32_MAX : value;
    memcpy(&out, &bounded, sizeof out);
    return out;
}

evtest_rc desk_ask_bench_step(desk_ask_bench *bench, const desk_ask_bench_ev *ev_spec) {
    evtest_event event = {.kind = ev_spec->kind, .len = ev_spec->len, .payload = ev_spec->payload,
                          .time_us = ev_spec->now_utc * 1000000};
    evtest_rc status;
    if (bench->kit.journal_used + DESK_ASK_BENCH_STEP > sizeof desk_ask_bench_journal) bench->kit.journal_used = 0;
    status = evtest_kit_step(&bench->kit, &event);
    if (status == EVTEST_OK) {
        desk_ask_bench_sync_jobs(bench);
        desk_ask_bench_capture_reply(bench);
    }
    return status;
}

evtest_rc desk_ask_bench_set_caller(desk_ask_bench *bench, uint32_t person, uint8_t enabled) {
    assist_desk_caller_set event = {.person = person, .enabled = enabled};
    desk_ask_bench_ev spec = {.kind = ASSIST_DESK_CALLER_SET, .len = sizeof event, .payload = &event,
                              .now_utc = DESK_ASK_BENCH_START_UTC};
    return desk_ask_bench_step(bench, &spec);
}

evtest_rc desk_ask_bench_set_site(desk_ask_bench *bench, uint8_t channel, uint16_t site_id, uint8_t flags) {
    assist_desk_site_set event = {.site_id = site_id, .channel = channel, .flags = flags};
    desk_ask_bench_ev spec = {.kind = ASSIST_DESK_SITE_SET, .len = sizeof event, .payload = &event,
                              .now_utc = DESK_ASK_BENCH_START_UTC};
    return desk_ask_bench_step(bench, &spec);
}

evtest_rc desk_ask_bench_set_lease_minutes(desk_ask_bench *bench, uint32_t minutes) {
    assist_desk_lease_minutes_set event = {.lease_minutes = minutes};
    desk_ask_bench_ev spec = {.kind = ASSIST_DESK_LEASE_MINUTES_SET, .len = sizeof event, .payload = &event,
                              .now_utc = DESK_ASK_BENCH_START_UTC};
    return desk_ask_bench_step(bench, &spec);
}

evtest_rc desk_ask_bench_tick(desk_ask_bench *bench, int64_t now_utc) {
    uint32_t secs = 0;
    clock_tick tick;
    desk_ask_bench_ev spec;
    if (now_utc > DESK_ASK_BENCH_START_UTC) {
        int64_t diff = now_utc - DESK_ASK_BENCH_START_UTC;
        if (diff <= UINT32_MAX) memcpy(&secs, &diff, sizeof secs);
    }
    tick = (clock_tick){.at_s = secs};
    spec = (desk_ask_bench_ev){.kind = ASSIST_CLOCK_TICK, .len = sizeof tick, .payload = &tick, .now_utc = now_utc};
    return desk_ask_bench_step(bench, &spec);
}

evtest_rc desk_ask_bench_ask_raw(desk_ask_bench *bench, const call_request *req, core_str_t tail, int64_t now_utc) {
    uint32_t fixed_len = desk_ask_bench_u32(sizeof *req);
    uint32_t tail_len = desk_ask_bench_u32(tail.len);
    desk_ask_bench_ev spec;
    if (tail.len > sizeof desk_ask_bench_packet - sizeof *req) return EVTEST_ARG;
    memcpy(desk_ask_bench_packet, req, sizeof *req);
    if (tail_len > 0 && tail.ptr != NULL) memcpy(desk_ask_bench_packet + sizeof *req, tail.ptr, tail_len);
    spec = (desk_ask_bench_ev){.kind = ASSIST_CALL_ASKED, .len = fixed_len + tail_len,
                               .payload = desk_ask_bench_packet, .now_utc = now_utc};
    return desk_ask_bench_step(bench, &spec);
}

evtest_rc desk_ask_bench_ask(desk_ask_bench *bench, const desk_ask_bench_call *call) {
    const char *args = call->args != NULL ? call->args : "{}";
    size_t raw_len = strlen(args);
    int64_t now_utc = call->now_utc != 0 ? call->now_utc : DESK_ASK_BENCH_START_UTC;
    core_str_t tail;
    call_request req;
    if (raw_len > CALL_ARGS_MAX) raw_len = CALL_ARGS_MAX;
    tail = (core_str_t){.ptr = args, .len = raw_len};
    req = (call_request){.ticket = {.conn = call->conn, .person = call->person,
                                    .tool = call->tool, .caller = call->caller},
                         .starts = 0, .address = {.system = 7u, .slot = ASSIST_SCOPE},
                         .args_bytes = desk_ask_bench_u32(raw_len)};
    return desk_ask_bench_ask_raw(bench, &req, tail, now_utc);
}

static void desk_ask_bench_fill_hash(const char *text, uint8_t image_count, uint8_t out_hash[ASSIST_HASH_BYTES]) {
    uint8_t text_digest[SHA256_BYTES];
    uint8_t images_digest[SHA256_BYTES];
    uint8_t joined[69];
    uint16_t text_len = desk_ask_bench_u16(strlen(text));
    char images[EDITORIAL_IMAGES_BYTES];
    memset(images, 0, sizeof images);
    if (image_count > 0) memcpy(images, "poster", 6u);
    (void)sha256_of(text, text_len, text_digest);
    (void)sha256_of(images, (size_t)image_count * EDITORIAL_IMAGE_NAME_BYTES, images_digest);
    memcpy(joined, text_digest, SHA256_BYTES);
    memcpy(joined + SHA256_BYTES, images_digest, SHA256_BYTES);
    joined[64] = image_count;
    memcpy(joined + 65, &text_len, 2);
    joined[67] = 'e';
    joined[68] = 'n';
    (void)sha256_of(joined, sizeof joined, out_hash);
}

static uint32_t desk_ask_bench_free_post(void) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_POSTS_CAP; idx++) {
        if (desk_ask_bench_content_storage.posts[idx].used == 0) return idx;
    }
    return POSTING_CONTENT_POSTS_CAP;
}

static uint32_t desk_ask_bench_free_pub(void) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_PUBS_CAP; idx++) {
        if (desk_ask_bench_content_storage.pubs[idx].used == 0) return idx;
    }
    return POSTING_CONTENT_PUBS_CAP;
}

static void desk_ask_bench_fill_post(posting_content_post *post, const desk_ask_bench_job_spec *spec,
                                     const uint8_t post_id[ASSIST_ID_BYTES],
                                     const uint8_t approval_hash[ASSIST_HASH_BYTES]) {
    uint16_t text_len = desk_ask_bench_u16(strlen(spec->text));
    uint8_t state = spec->approved != 0 ? EDITORIAL_POST_SCHEDULED_STATE : EDITORIAL_POST_DRAFT;
    *post = (posting_content_post){.revision = 1u, .text_bytes = text_len, .channel = spec->channel,
                                   .image_count = spec->image_count, .lang = {'e', 'n'}, .state = state,
                                   .has_approval = spec->approved, .used = 1u};
    memcpy(post->post_id, post_id, ASSIST_ID_BYTES);
    desk_ask_bench_id(post->event_id, 0x20u, spec->num);
    memcpy(post->approved_hash, approval_hash, ASSIST_HASH_BYTES);
    if (spec->image_count > 0) memcpy(post->images, "poster", 6u);
    if (text_len > 0) memcpy(post->text, spec->text, text_len);
}

static bool desk_ask_bench_seed_content(const desk_ask_bench_job_spec *spec, const uint8_t post_id[ASSIST_ID_BYTES],
                                        const uint8_t pub_id[ASSIST_ID_BYTES],
                                        const uint8_t approval_hash[ASSIST_HASH_BYTES]) {
    uint32_t post_slot = desk_ask_bench_free_post();
    uint32_t pub_slot = desk_ask_bench_free_pub();
    posting_content_pub *pub;
    if (post_slot == POSTING_CONTENT_POSTS_CAP || pub_slot == POSTING_CONTENT_PUBS_CAP) return false;
    desk_ask_bench_fill_post(&desk_ask_bench_content_storage.posts[post_slot], spec, post_id, approval_hash);
    pub = &desk_ask_bench_content_storage.pubs[pub_slot];
    memset(pub, 0, sizeof *pub);
    memcpy(pub->pub_id, pub_id, ASSIST_ID_BYTES);
    memcpy(pub->post_id, post_id, ASSIST_ID_BYTES);
    pub->due_utc = spec->due_utc;
    pub->revision = 1u;
    pub->channel = spec->channel;
    pub->mode = EDITORIAL_MODE_DESK;
    pub->state = EDITORIAL_PUB_DUE_STATE;
    pub->used = 1u;
    return true;
}

static void desk_ask_bench_fill_opened(assist_job_opened *opened, const desk_ask_bench_job_spec *spec,
                                       const uint8_t job_id[ASSIST_ID_BYTES], const uint8_t pub_id[ASSIST_ID_BYTES]) {
    memset(opened, 0, sizeof *opened);
    memcpy(opened->job_id, job_id, ASSIST_ID_BYTES);
    memcpy(opened->pub_id, pub_id, ASSIST_ID_BYTES);
    desk_ask_bench_id(opened->post_id, 0x10u, spec->num);
    opened->due_utc = spec->due_utc;
    opened->revision = 1u;
    opened->channel = spec->channel;
    opened->playbook_name_bytes = 7u;
    desk_ask_bench_fill(opened->playbook_hash, ASSIST_HASH_BYTES, spec->playbook_byte);
    memcpy(opened->playbook_name, "site_pb", 7u);
}

bool desk_ask_bench_seed_job(const desk_ask_bench_job_spec *spec, uint8_t out_job_id[ASSIST_ID_BYTES],
                             uint8_t out_pub_id[ASSIST_ID_BYTES]) {
    uint8_t post_id[ASSIST_ID_BYTES];
    uint8_t approval_hash[ASSIST_HASH_BYTES];
    assist_job_opened opened;
    ev_head head = {.kind = ASSIST_JOB_OPENED, .len = sizeof opened, .seq = spec->num};
    desk_ask_bench_id(post_id, 0x10u, spec->num);
    if (!desk_jobs_pub_key(post_id, 1u, spec->channel, out_pub_id)) return false;
    if (!desk_jobs_job_key(out_pub_id, out_job_id)) return false;
    desk_ask_bench_fill_hash(spec->text, spec->image_count, approval_hash);
    if (!desk_ask_bench_seed_content(spec, post_id, out_pub_id, approval_hash)) return false;
    desk_ask_bench_fill_opened(&opened, spec, out_job_id, out_pub_id);
    memcpy(opened.approval_hash, approval_hash, ASSIST_HASH_BYTES);
    return desk_jobs_fold(&desk_ask_bench_jobs_storage, &head, &opened);
}

uint32_t desk_ask_bench_count(const desk_ask_bench *bench, uint16_t kind) {
    uint32_t total = 0;
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench->kit.bench, idx, &head, &payload) && head.kind == kind) total += 1u;
    }
    return total;
}

bool desk_ask_bench_audit(const desk_ask_bench *bench, assist_desk_audited *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!desk_ask_bench_first(bench, ASSIST_DESK_AUDITED, &head, &payload) || head.len != sizeof *out) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}

bool desk_ask_bench_blob_audit(const desk_ask_bench *bench, assist_desk_blob_audited *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!desk_ask_bench_first(bench, ASSIST_DESK_BLOB_AUDITED, &head, &payload) || head.len != sizeof *out) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}

bool desk_ask_bench_claimed(const desk_ask_bench *bench, assist_job_claimed *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!desk_ask_bench_first(bench, ASSIST_JOB_CLAIMED, &head, &payload) || head.len != sizeof *out) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}

bool desk_ask_bench_reported(const desk_ask_bench *bench, assist_job_reported *out, unsigned char *tail,
                             uint32_t *tail_len) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t fixed_len = desk_ask_bench_u32(sizeof *out);
    if (!desk_ask_bench_first(bench, ASSIST_JOB_REPORTED, &head, &payload) || head.len < fixed_len) return false;
    memcpy(out, payload, sizeof *out);
    if (tail_len != NULL) *tail_len = head.len - fixed_len;
    if (tail != NULL && head.len > fixed_len) {
        memcpy(tail, payload + fixed_len, head.len - fixed_len);
    }
    return true;
}

bool desk_ask_bench_renewed(const desk_ask_bench *bench, assist_lease_renewed *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!desk_ask_bench_first(bench, ASSIST_LEASE_RENEWED, &head, &payload) || head.len != sizeof *out) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}

bool desk_ask_bench_expired(const desk_ask_bench *bench, assist_lease_expired *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!desk_ask_bench_first(bench, ASSIST_LEASE_EXPIRED, &head, &payload) || head.len != sizeof *out) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}

bool desk_ask_bench_records_valid(const desk_ask_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        const ev_entry *entry;
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) return false;
        entry = evcat_entry(&assist_catalog, head.kind);
        if (entry == NULL) return false;
        if (evcat_values(entry, payload, head.len) != EVCAT_VALID) return false;
    }
    return true;
}
