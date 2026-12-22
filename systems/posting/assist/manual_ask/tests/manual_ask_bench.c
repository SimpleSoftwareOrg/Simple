#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/assist/manual_ask/tests/manual_ask_bench.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/venue/people/catalog/people_catalog.h"

static manual_ask_state manual_ask_bench_own_storage;
static manual_state manual_ask_bench_manual_storage;
static desk_setup_state manual_ask_bench_owners_storage;
static posting_content_state manual_ask_bench_content_storage;
static _Alignas(16) unsigned char manual_ask_bench_area[MANUAL_ASK_BENCH_AREA];
static _Alignas(16) unsigned char manual_ask_bench_journal[MANUAL_ASK_BENCH_JOURNAL];
static _Alignas(16) unsigned char manual_ask_bench_scratch[sizeof(manual_ask_scratch) + 4096];
static _Alignas(8) unsigned char manual_ask_bench_packet[CALL_REQUEST_BYTES + CALL_ARGS_MAX];

static const ev_selector manual_ask_stub_manual_sel[] = {
    {.name = "assist.manual", .bytes = sizeof(manual_state)}};
static const ev_selector manual_ask_stub_owners_sel[] = {
    {.name = "assist.setup_owners", .bytes = sizeof(desk_setup_state)}};
static const ev_selector manual_ask_stub_content_sel[] = {
    {.name = "posting.content", .bytes = sizeof(posting_content_state)}};

static const ev_module manual_ask_stub_manual = {
    .name = "assist.manual", .selectors = manual_ask_stub_manual_sel, .selector_count = 1,
    .state_bytes = sizeof(manual_state)};
static const ev_module manual_ask_stub_owners = {
    .name = "assist.setup_owners", .selectors = manual_ask_stub_owners_sel, .selector_count = 1,
    .state_bytes = sizeof(desk_setup_state)};
static const ev_module manual_ask_stub_content = {
    .name = "posting.content", .selectors = manual_ask_stub_content_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_content_state)};

static const ev_instance manual_ask_bench_shared[] = {
    {.module = &manual_ask_stub_content, .state = &manual_ask_bench_content_storage,
     .state_bytes = sizeof manual_ask_bench_content_storage},
};

enum { MANUAL_ASK_BENCH_FOREIGN_BASE = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS };

static const ev_entry *const manual_ask_bench_foreign_entries[] = {
    &editorial_posting_editor_set_entry,
    &editorial_posting_approver_set_entry,
    &editorial_channel_set_entry,
    &editorial_channel_desc_entry,
};

static const ev_catalog manual_ask_bench_foreign = {
    .name = "posting.foreign", .scope = EV_SCOPE_FOREIGN,
    .entries = manual_ask_bench_foreign_entries, .entry_count = 4,
};

static const ev_bind manual_ask_bench_binds[] = {
    {0, MANUAL_ASK_BENCH_FOREIGN_BASE + 0},
    {1, MANUAL_ASK_BENCH_FOREIGN_BASE + 1},
    {2, MANUAL_ASK_BENCH_FOREIGN_BASE + 2},
    {3, MANUAL_ASK_BENCH_FOREIGN_BASE + 3},
};

static const ev_instance manual_ask_bench_instances[] = {
    {.module = &manual_ask_module, .state = &manual_ask_bench_own_storage,
     .state_bytes = sizeof manual_ask_bench_own_storage, .binds = manual_ask_bench_binds, .bind_count = 4},
    {.module = &manual_ask_stub_manual, .state = &manual_ask_bench_manual_storage,
     .state_bytes = sizeof manual_ask_bench_manual_storage},
    {.module = &manual_ask_stub_owners, .state = &manual_ask_bench_owners_storage,
     .state_bytes = sizeof manual_ask_bench_owners_storage},
};

static const ev_subsystem manual_ask_bench_subsystem = {
    .name = "assist", .catalog = &assist_catalog, .instances = manual_ask_bench_instances,
    .instance_count = sizeof manual_ask_bench_instances / sizeof manual_ask_bench_instances[0],
};

static const ev_kind_ref manual_ask_bench_inputs[] = {
    {ASSIST_CALL_ASKED, &call_asked_entry},
    {ASSIST_IO_BLOB_STORED, &io_blob_stored_entry},
};

void manual_ask_bench_reset_facts(manual_ask_bench *bench) {
    manual_ask_init(&manual_ask_bench_own_storage);
    manual_init(&manual_ask_bench_manual_storage);
    memset(&manual_ask_bench_owners_storage, 0, sizeof manual_ask_bench_owners_storage);
    memset(&manual_ask_bench_content_storage, 0, sizeof manual_ask_bench_content_storage);
    memset(manual_ask_bench_area, 0, sizeof manual_ask_bench_area);
    bench->kit.journal_used = 0;
    bench->kit.bench.next_seq = 1u;
    bench->kit.bench.outputs = 0;
    bench->kit.bench.output_bytes = 0;
    bench->kit.spoiled = false;
    bench->has_reply = 0u;
    bench->reply_error = 0u;
    bench->reply_text[0] = '\0';
}

bool manual_ask_bench_open(manual_ask_bench *bench) {
    evwire_report report;
    evtest_config cfg = {.system_name = "posting", .subsystem = &manual_ask_bench_subsystem,
                         .foreign = &manual_ask_bench_foreign,
                         .shared = manual_ask_bench_shared, .shared_count = 1,
                         .module = "assist.manual_ask", .area = manual_ask_bench_area,
                         .area_bytes = sizeof manual_ask_bench_area, .scratch = manual_ask_bench_scratch,
                         .scratch_bytes = sizeof manual_ask_bench_scratch, .system_number = 7u};
    evtest_kit_config extra = {.journal = manual_ask_bench_journal, .journal_bytes = sizeof manual_ask_bench_journal,
                               .step_bytes = MANUAL_ASK_BENCH_STEP, .inputs = manual_ask_bench_inputs,
                               .input_count = sizeof manual_ask_bench_inputs / sizeof manual_ask_bench_inputs[0]};
    memset(bench, 0, sizeof *bench);
    manual_ask_bench_reset_facts(bench);
    return evtest_kit_open(&bench->kit, &cfg, &extra, &report) == EVTEST_OK;
}

manual_ask_state *manual_ask_bench_state(void) { return &manual_ask_bench_own_storage; }
manual_state *manual_ask_bench_manual(void) { return &manual_ask_bench_manual_storage; }
desk_setup_state *manual_ask_bench_owners(void) { return &manual_ask_bench_owners_storage; }
posting_content_state *manual_ask_bench_content(void) { return &manual_ask_bench_content_storage; }

void manual_ask_bench_id(uint8_t out[ASSIST_ID_BYTES], uint8_t tag, uint32_t num) {
    uint32_t low = num & 0xFFu;
    uint8_t byte = 0u;
    memset(out, 0, ASSIST_ID_BYTES);
    memcpy(&byte, &low, sizeof byte);
    out[0] = tag;
    out[15] = byte;
}

void manual_ask_bench_hex(const uint8_t *bytes, size_t len, char *out) {
    static const char hex[] = "0123456789abcdef";
    for (size_t idx = 0u; idx < len; idx++) {
        out[idx * 2u] = hex[(bytes[idx] >> 4u) & 0x0Fu];
        out[idx * 2u + 1u] = hex[bytes[idx] & 0x0Fu];
    }
    out[len * 2u] = '\0';
}

static uint8_t manual_ask_bench_u8(size_t value) {
    uint8_t out = 0u;
    size_t bounded = value > UINT8_MAX ? UINT8_MAX : value;
    memcpy(&out, &bounded, sizeof out);
    return out;
}

static uint16_t manual_ask_bench_u16(size_t value) {
    uint16_t out = 0u;
    size_t bounded = value > UINT16_MAX ? UINT16_MAX : value;
    memcpy(&out, &bounded, sizeof out);
    return out;
}

static uint32_t manual_ask_bench_u32(size_t value) {
    uint32_t out = 0u;
    size_t bounded = value > UINT32_MAX ? UINT32_MAX : value;
    memcpy(&out, &bounded, sizeof out);
    return out;
}

typedef struct manual_ask_bench_owner_ev {
    uint16_t kind;
    uint16_t reserved;
    uint32_t fixed_len;
    const void *fixed;
    const char *tail;
    size_t tail_len;
} manual_ask_bench_owner_ev;

static void manual_ask_bench_fold_owner(const manual_ask_bench_owner_ev *spec) {
    unsigned char buf[256];
    ev_head head = {.kind = spec->kind, .len = manual_ask_bench_u32(spec->fixed_len + spec->tail_len), .time_us = 1000};
    memcpy(buf, spec->fixed, spec->fixed_len);
    if (spec->tail_len > 0u) memcpy(buf + spec->fixed_len, spec->tail, spec->tail_len);
    (void)desk_setup_fold(&manual_ask_bench_owners_storage, &head, buf);
}

void manual_ask_bench_seed_owner(uint32_t person, const char *email) {
    static const char owner_name[] = "owner";
    size_t name_len = sizeof owner_name - 1u;
    size_t len = strlen(email);
    char both[160];
    people_added added = {.person = person, .name_bytes = manual_ask_bench_u16(name_len),
                          .email_bytes = manual_ask_bench_u16(len)};
    people_email_set email_ev = {.person = person, .email_bytes = manual_ask_bench_u16(len)};
    people_owners_seeded seed = {.count = 1u, .email_1_bytes = manual_ask_bench_u8(len)};
    memcpy(both, owner_name, name_len);
    memcpy(both + name_len, email, len);
    manual_ask_bench_fold_owner(&(manual_ask_bench_owner_ev){POSTING_FOREIGN_PEOPLE_ADDED, 0u,
                                                             manual_ask_bench_u32(sizeof added), &added, both,
                                                             name_len + len});
    manual_ask_bench_fold_owner(&(manual_ask_bench_owner_ev){POSTING_FOREIGN_PEOPLE_EMAIL_SET, 0u,
                                                             manual_ask_bench_u32(sizeof email_ev), &email_ev, email,
                                                             len});
    manual_ask_bench_fold_owner(&(manual_ask_bench_owner_ev){POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, 0u,
                                                             manual_ask_bench_u32(sizeof seed), &seed, email, len});
}

void manual_ask_bench_seed_editor(uint32_t person, uint8_t role) {
    editorial_posting_editor_set item = {.person = person, .role = role};
    ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof item, .time_us = 1000};
    (void)manual_ask_fold(&manual_ask_bench_own_storage, &head, &item);
}

void manual_ask_bench_seed_approver(uint32_t person, uint8_t enabled) {
    editorial_posting_approver_set item = {.person = person, .enabled = enabled};
    ev_head head = {.kind = EDITORIAL_POSTING_APPROVER_SET, .len = sizeof item, .time_us = 1000};
    (void)manual_ask_fold(&manual_ask_bench_own_storage, &head, &item);
}

void manual_ask_bench_seed_site(uint8_t channel, const char *name) {
    size_t len = strlen(name);
    editorial_channel_set item = {.channel = channel, .mode = 2u, .enabled = 1u, .lang_count = 1u,
                                  .name_bytes = manual_ask_bench_u8(len)};
    unsigned char buf[sizeof item + 32];
    ev_head head = {.kind = EDITORIAL_CHANNEL_SET, .len = manual_ask_bench_u32(sizeof item + len), .time_us = 1000};
    memcpy(buf, &item, sizeof item);
    memcpy(buf + sizeof item, name, len);
    (void)manual_ask_fold(&manual_ask_bench_own_storage, &head, buf);
}

static uint32_t manual_ask_bench_free_post(void) {
    for (uint32_t idx = 0u; idx < POSTING_CONTENT_POSTS_CAP; idx++) {
        if (manual_ask_bench_content_storage.posts[idx].used == 0u) return idx;
    }
    return POSTING_CONTENT_POSTS_CAP;
}

static uint32_t manual_ask_bench_free_pub(void) {
    for (uint32_t idx = 0u; idx < POSTING_CONTENT_PUBS_CAP; idx++) {
        if (manual_ask_bench_content_storage.pubs[idx].used == 0u) return idx;
    }
    return POSTING_CONTENT_PUBS_CAP;
}

static void manual_ask_bench_fill_hash(const char *text, size_t text_len, uint8_t image_count,
                                       uint8_t out_hash[ASSIST_HASH_BYTES]) {
    uint8_t text_digest[SHA256_BYTES];
    uint8_t images_digest[SHA256_BYTES];
    uint8_t images[EDITORIAL_IMAGES_MAX * EDITORIAL_IMAGE_NAME_BYTES] = {0};
    uint8_t joined[SHA256_BYTES * 2u + 5u] = {0};
    uint16_t len16 = manual_ask_bench_u16(text_len);
    if (image_count > 0u) memcpy(images, "poster", 6u);
    (void)sha256_of(text, text_len, text_digest);
    (void)sha256_of(images, (size_t)image_count * EDITORIAL_IMAGE_NAME_BYTES, images_digest);
    memcpy(joined, text_digest, SHA256_BYTES);
    memcpy(joined + SHA256_BYTES, images_digest, SHA256_BYTES);
    joined[64] = image_count;
    memcpy(joined + 65u, &len16, 2u);
    joined[67] = 'e';
    joined[68] = 'n';
    (void)sha256_of(joined, sizeof joined, out_hash);
}

static void manual_ask_bench_fill_post(posting_content_post *post, const manual_ask_bench_pack_spec *spec,
                                       const uint8_t post_id[ASSIST_ID_BYTES], size_t text_len) {
    uint8_t state = spec->approved != 0u ? EDITORIAL_POST_SCHEDULED_STATE : EDITORIAL_POST_DRAFT;
    *post = (posting_content_post){.revision = 1u, .text_bytes = manual_ask_bench_u16(text_len),
                                   .channel = spec->channel, .image_count = spec->image_count, .lang = {'e', 'n'},
                                   .state = state, .has_approval = spec->approved, .used = 1u};
    memcpy(post->post_id, post_id, ASSIST_ID_BYTES);
    manual_ask_bench_id(post->event_id, 0xE1u, spec->num);
    if (spec->image_count > 0u) memcpy(post->images, "poster", 6u);
    if (text_len > 0u) memcpy(post->text, spec->text, text_len);
}

static void manual_ask_bench_fill_pub(posting_content_pub *pub, const manual_ask_bench_pack_spec *spec,
                                      const uint8_t post_id[ASSIST_ID_BYTES],
                                      const uint8_t pub_id[ASSIST_ID_BYTES]) {
    memset(pub, 0, sizeof *pub);
    memcpy(pub->pub_id, pub_id, ASSIST_ID_BYTES);
    memcpy(pub->post_id, post_id, ASSIST_ID_BYTES);
    pub->due_utc = spec->due_utc;
    pub->revision = 1u;
    pub->channel = spec->channel;
    pub->mode = EDITORIAL_MODE_MANUAL;
    pub->state = EDITORIAL_PUB_DUE_STATE;
    pub->used = 1u;
}

static bool manual_ask_bench_seed_content(const manual_ask_bench_pack_spec *spec,
                                          const uint8_t post_id[ASSIST_ID_BYTES],
                                          const uint8_t pub_id[ASSIST_ID_BYTES],
                                          uint8_t approval_hash[ASSIST_HASH_BYTES]) {
    uint32_t post_slot = manual_ask_bench_free_post();
    uint32_t pub_slot = manual_ask_bench_free_pub();
    size_t text_len = spec->text != NULL ? strlen(spec->text) : 0u;
    posting_content_post *post;
    if (post_slot >= POSTING_CONTENT_POSTS_CAP || pub_slot >= POSTING_CONTENT_PUBS_CAP) return false;
    if (text_len > EDITORIAL_TEXT_MAX) return false;
    post = &manual_ask_bench_content_storage.posts[post_slot];
    manual_ask_bench_fill_post(post, spec, post_id, text_len);
    manual_ask_bench_fill_hash(post->text, text_len, spec->image_count, approval_hash);
    memcpy(post->approved_hash, approval_hash, ASSIST_HASH_BYTES);
    manual_ask_bench_fill_pub(&manual_ask_bench_content_storage.pubs[pub_slot], spec, post_id, pub_id);
    return true;
}

bool manual_ask_bench_seed_pack(const manual_ask_bench_pack_spec *spec, uint8_t out_pub_id[ASSIST_ID_BYTES],
                                uint8_t out_post_id[ASSIST_ID_BYTES]) {
    uint8_t approval_hash[ASSIST_HASH_BYTES];
    assist_manual_opened opened;
    ev_head head;
    manual_ask_bench_id(out_post_id, 0x10u, spec->num);
    if (!manual_pub_key(out_post_id, 1u, spec->channel, out_pub_id)) return false;
    if (!manual_ask_bench_seed_content(spec, out_post_id, out_pub_id, approval_hash)) return false;
    if (spec->site_name != NULL) manual_ask_bench_seed_site(spec->channel, spec->site_name);
    memset(&opened, 0, sizeof opened);
    memcpy(opened.pub_id, out_pub_id, ASSIST_ID_BYTES);
    memcpy(opened.post_id, out_post_id, ASSIST_ID_BYTES);
    opened.due_utc = spec->due_utc;
    opened.revision = 1u;
    opened.channel = spec->channel;
    memcpy(opened.approval_hash, approval_hash, ASSIST_HASH_BYTES);
    head = (ev_head){.kind = ASSIST_MANUAL_OPENED, .len = sizeof opened, .time_us = 1000};
    return manual_fold(&manual_ask_bench_manual_storage, &head, &opened);
}

static void manual_ask_bench_decode_reply(manual_ask_bench *bench, const ev_head *head,
                                          const unsigned char *payload) {
    call_reply reply;
    core_buf_t buf;
    memcpy(&reply, payload, sizeof reply);
    if (head->len != sizeof reply + reply.bytes) return;
    if (!core_buf_init(&buf, bench->reply_text, sizeof bench->reply_text - 1u)) return;
    if (rows_render(payload + sizeof reply, reply.bytes, &buf) != ROWS_RENDERED) return;
    bench->reply_text[core_buf_len(&buf)] = '\0';
    bench->reply_error = reply.is_error;
    bench->has_reply = 1u;
}

static void manual_ask_bench_capture_reply(manual_ask_bench *bench) {
    ev_head head;
    const unsigned char *payload;
    bench->has_reply = 0u;
    bench->reply_error = 0u;
    bench->reply_text[0] = '\0';
    for (uint32_t idx = 0u; idx < bench->kit.bench.outputs; idx++) {
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) continue;
        if (head.kind != ASSIST_CALL_REPLY || head.len < sizeof(call_reply)) continue;
        manual_ask_bench_decode_reply(bench, &head, payload);
        return;
    }
}

evtest_rc manual_ask_bench_ask_raw(manual_ask_bench *bench, const call_request *req, core_str_t tail,
                                   int64_t now_utc) {
    evtest_event event = {.kind = ASSIST_CALL_ASKED, .len = manual_ask_bench_u32(sizeof *req + tail.len),
                          .payload = manual_ask_bench_packet, .time_us = now_utc * 1000000};
    evtest_rc result;
    if (bench->kit.journal_used + MANUAL_ASK_BENCH_STEP > sizeof manual_ask_bench_journal) bench->kit.journal_used = 0;
    memcpy(manual_ask_bench_packet, req, sizeof *req);
    if (tail.len > 0u && tail.ptr != NULL) memcpy(manual_ask_bench_packet + sizeof *req, tail.ptr, tail.len);
    result = evtest_kit_step(&bench->kit, &event);
    manual_ask_bench_capture_reply(bench);
    return result;
}


evtest_rc manual_ask_bench_ask(manual_ask_bench *bench, const manual_ask_bench_call *call) {
    core_str_t args = call->args != NULL ? core_str_from_cstr(call->args) : (core_str_t){"{}", 2u};
    call_request req = {.ticket = {.conn = call->conn == 0u ? 1u : call->conn, .person = call->person,
                                   .tool = call->tool, .caller = call->caller},
                        .starts = 10u,
                        .address = {.system = 7u, .slot = ASSIST_SCOPE},
                        .args_bytes = manual_ask_bench_u32(args.len)};
    return manual_ask_bench_ask_raw(bench, &req, args,
                                    call->now_utc == 0 ? MANUAL_ASK_BENCH_START_UTC : call->now_utc);
}

uint32_t manual_ask_bench_count(const manual_ask_bench *bench, uint16_t kind) {
    ev_head head;
    const unsigned char *payload;
    uint32_t count = 0u;
    for (uint32_t idx = 0u; idx < bench->kit.bench.outputs; idx++) {
        if (evtest_output(&bench->kit.bench, idx, &head, &payload) && head.kind == kind) count += 1u;
    }
    return count;
}

bool manual_ask_bench_audit(const manual_ask_bench *bench, assist_manual_audited *out) {
    ev_head head;
    const unsigned char *payload;
    for (uint32_t idx = 0u; idx < bench->kit.bench.outputs; idx++) {
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) continue;
        if (head.kind == ASSIST_MANUAL_AUDITED && head.len == sizeof *out) {
            memcpy(out, payload, sizeof *out);
            return true;
        }
    }
    return false;
}

bool manual_ask_bench_link(const manual_ask_bench *bench, assist_manual_link_recorded *out, char *url_out,
                           uint32_t *url_len) {
    ev_head head;
    const unsigned char *payload;
    for (uint32_t idx = 0u; idx < bench->kit.bench.outputs; idx++) {
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) continue;
        if (head.kind != ASSIST_MANUAL_LINK_RECORDED || head.len < sizeof *out) continue;
        memcpy(out, payload, sizeof *out);
        *url_len = head.len - manual_ask_bench_u32(sizeof *out);
        if (*url_len > 0u && *url_len <= ASSIST_URL_MAX) memcpy(url_out, payload + sizeof *out, *url_len);
        return true;
    }
    return false;
}

bool manual_ask_bench_closed(const manual_ask_bench *bench, assist_manual_closed *out) {
    ev_head head;
    const unsigned char *payload;
    for (uint32_t idx = 0u; idx < bench->kit.bench.outputs; idx++) {
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) continue;
        if (head.kind == ASSIST_MANUAL_CLOSED && head.len == sizeof *out) {
            memcpy(out, payload, sizeof *out);
            return true;
        }
    }
    return false;
}

bool manual_ask_bench_blob_part(const manual_ask_bench *bench, io_blob_part *out, unsigned char *buf,
                                uint32_t *out_len) {
    ev_head head;
    const unsigned char *payload;
    for (uint32_t idx = 0u; idx < bench->kit.bench.outputs; idx++) {
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) continue;
        if (head.kind != ASSIST_IO_BLOB_PART || head.len < sizeof *out) continue;
        memcpy(out, payload, sizeof *out);
        *out_len = head.len - manual_ask_bench_u32(sizeof *out);
        if (*out_len > 0u) memcpy(buf, payload + sizeof *out, *out_len);
        return true;
    }
    return false;
}

bool manual_ask_bench_records_valid(const manual_ask_bench *bench) {
    ev_head head;
    const unsigned char *payload;
    for (uint32_t idx = 0u; idx < bench->kit.bench.outputs; idx++) {
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) return false;
        if (head.kind < ASSIST_SCOPE * EV_SCOPE_KINDS) return false;
        uint32_t entry_idx = head.kind - ASSIST_SCOPE * EV_SCOPE_KINDS;
        if (entry_idx >= assist_catalog.entry_count) return false;
        if (evcat_values(assist_catalog.entries[entry_idx], payload, head.len) != EVCAT_VALID) return false;
    }
    return true;
}
