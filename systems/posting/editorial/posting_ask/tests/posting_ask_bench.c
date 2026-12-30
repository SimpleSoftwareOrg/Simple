#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench_refusal.h"
#include "rt/require.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

static posting_ask_state ask_bench_ask_state;
static posts_state ask_bench_posts_state;
static publications_book ask_bench_pubs_state;
static drafting_state ask_bench_drafting_state;
static rules_state ask_bench_rules_state;
static posting_content_state ask_bench_content_state;
static schedule_state ask_bench_schedule_state;
static week_batch_state ask_bench_week_state;
static pub_follow_state ask_bench_follow_state;
static pub_marks_state ask_bench_marks_state;
static posting_alerts_state ask_bench_alerts_state;
static posting_ask_scratch ask_bench_judge_room;
static _Alignas(16) unsigned char ask_bench_area[POSTING_ASK_BENCH_AREA];
static _Alignas(16) unsigned char ask_bench_journal[POSTING_ASK_BENCH_JOURNAL];
static _Alignas(16) unsigned char ask_bench_scratch[sizeof(posting_ask_scratch) * 2u];
static _Alignas(8) unsigned char ask_bench_sent[CALL_REQUEST_BYTES + CALL_ARGS_MAX];
static _Alignas(8) unsigned char ask_bench_seed_buf[sizeof(editorial_post_drafted) + EDITORIAL_TEXT_MAX];

static const ev_selector ask_stub_posts_sel[] = {{.name = "editorial.posts", .bytes = sizeof(posts_state)}};
static const ev_selector ask_stub_pubs_sel[] = {{.name = "editorial.publications", .bytes = sizeof(publications_book)}};
static const ev_selector ask_stub_draft_sel[] = {{.name = "editorial.drafting", .bytes = sizeof(drafting_state)}};
static const ev_selector ask_stub_rules_sel[] = {{.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_selector ask_stub_content_sel[] = {
    {.name = "posting.content", .bytes = sizeof(posting_content_state)}};
static const ev_selector ask_stub_schedule_sel[] = {{.name = "editorial.schedule", .bytes = sizeof(schedule_state)}};

static const ev_selector ask_stub_follow_sel[] = {{.name = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)}};
static const ev_selector ask_stub_alerts_sel[] = {{.name = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)}};
static const ev_selector ask_stub_marks_sel[] = {{.name = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)}};
static const ev_selector ask_stub_week_sel[] = {{.name = "editorial.week_batch", .bytes = sizeof(week_batch_state)}};

static const ev_module ask_stub_posts = {
    .name = "editorial.posts", .selectors = ask_stub_posts_sel, .selector_count = 1, .state_bytes = sizeof(posts_state)};
static const ev_module ask_stub_pubs = {
    .name = "editorial.publications", .selectors = ask_stub_pubs_sel, .selector_count = 1,
    .state_bytes = sizeof(publications_book)};
static const ev_module ask_stub_draft = {
    .name = "editorial.drafting", .selectors = ask_stub_draft_sel, .selector_count = 1,
    .state_bytes = sizeof(drafting_state)};
static const ev_module ask_stub_rules = {
    .name = "editorial.rules", .selectors = ask_stub_rules_sel, .selector_count = 1, .state_bytes = sizeof(rules_state)};
static const ev_module ask_stub_content = {
    .name = "posting.content", .selectors = ask_stub_content_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_content_state)};
static const ev_module ask_stub_schedule = {
    .name = "editorial.schedule", .selectors = ask_stub_schedule_sel, .selector_count = 1,
    .state_bytes = sizeof(schedule_state)};

static const ev_module ask_stub_week = {
    .name = "editorial.week_batch", .selectors = ask_stub_week_sel, .selector_count = 1,
    .state_bytes = sizeof(week_batch_state)};

static const ev_module ask_stub_follow = {
    .name = "editorial.pub_follow", .selectors = ask_stub_follow_sel, .selector_count = 1,
    .state_bytes = sizeof(pub_follow_state)};

static const ev_module ask_stub_marks = {
    .name = "editorial.pub_marks", .selectors = ask_stub_marks_sel, .selector_count = 1,
    .state_bytes = sizeof(pub_marks_state)};

static const ev_module ask_stub_alerts = {
    .name = "editorial.posting_alerts", .selectors = ask_stub_alerts_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_alerts_state)};

static const ev_instance ask_bench_instances[] = {
    {.module = &posting_ask_module, .state = &ask_bench_ask_state, .state_bytes = sizeof ask_bench_ask_state},
    {.module = &ask_stub_posts, .state = &ask_bench_posts_state, .state_bytes = sizeof ask_bench_posts_state},
    {.module = &ask_stub_pubs, .state = &ask_bench_pubs_state, .state_bytes = sizeof ask_bench_pubs_state},
    {.module = &ask_stub_draft, .state = &ask_bench_drafting_state, .state_bytes = sizeof ask_bench_drafting_state},
    {.module = &ask_stub_rules, .state = &ask_bench_rules_state, .state_bytes = sizeof ask_bench_rules_state},
    {.module = &ask_stub_schedule, .state = &ask_bench_schedule_state, .state_bytes = sizeof ask_bench_schedule_state},
    {.module = &ask_stub_week, .state = &ask_bench_week_state, .state_bytes = sizeof ask_bench_week_state},
    {.module = &ask_stub_follow, .state = &ask_bench_follow_state, .state_bytes = sizeof ask_bench_follow_state},
    {.module = &ask_stub_marks, .state = &ask_bench_marks_state, .state_bytes = sizeof ask_bench_marks_state},
    {.module = &ask_stub_alerts, .state = &ask_bench_alerts_state, .state_bytes = sizeof ask_bench_alerts_state},
};

static const ev_instance ask_bench_shared[] = {
    {.module = &ask_stub_content, .state = &ask_bench_content_state, .state_bytes = sizeof ask_bench_content_state},
};

static const ev_subsystem ask_bench_subsystem = {
    .name = "editorial", .catalog = &editorial_catalog, .instances = ask_bench_instances,
    .instance_count = sizeof ask_bench_instances / sizeof ask_bench_instances[0],
};

static const ev_kind_ref ask_bench_inputs[] = {
    {EDITORIAL_CALL_ASKED, &call_asked_entry},
    {EDITORIAL_POSTING_APPROVER_SET, &editorial_posting_approver_set_entry},
    {EDITORIAL_POSTING_EDITOR_SET, &editorial_posting_editor_set_entry},
    {EDITORIAL_POSTING_AUDITED, &editorial_posting_audited_entry},
};

static uint8_t ask_bench_byte(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t out;
    memcpy(&out, &masked, sizeof out);
    return out;
}

static bool ask_bench_u16(size_t value, uint16_t *out) {
    if (value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool ask_bench_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static const unsigned char *ask_bench_lookup_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    posting_ask_bench *bench = context;
    if (bench == NULL || bench->hide_blobs || hash == NULL || bytes == NULL) return NULL;
    for (size_t idx = 0; idx < POSTING_ASK_BENCH_BLOBS; idx++) {
        if (bench->blobs[idx].used == 0) continue;
        if (memcmp(bench->blobs[idx].hash, hash, EDITORIAL_HASH_BYTES) != 0) continue;
        *bytes = bench->blobs[idx].bytes;
        return bench->blobs[idx].data;
    }
    return NULL;
}

static void open_channels(void) {
    posting_alerts_init(&ask_bench_alerts_state);
    for (uint32_t channel = 1u; channel <= EDITORIAL_CHANNELS_MAX; channel++) {
        posting_alerts_note_switch(&ask_bench_alerts_state, ask_bench_byte(channel), true);
    }
}

static void ask_bench_reset_kit(posting_ask_bench *bench) {
    bench->kit.journal_used = 0;
    bench->kit.bench.next_seq = 1u;
    bench->kit.bench.outputs = 0;
    memset(ask_bench_area, 0, bench->kit.bench.output_bytes);
    bench->kit.bench.output_bytes = 0;
    bench->kit.spoiled = false;
}

void posting_ask_bench_reset_facts(posting_ask_bench *bench) {
    posting_ask_init(&ask_bench_ask_state.access);
    posts_init(&ask_bench_posts_state);
    memset(&ask_bench_pubs_state, 0, sizeof ask_bench_pubs_state);
    drafting_init(&ask_bench_drafting_state);
    rules_state_init(&ask_bench_rules_state);
    memset(&ask_bench_content_state, 0, sizeof ask_bench_content_state);
    schedule_init(&ask_bench_schedule_state);
    week_batch_init(&ask_bench_week_state);
    pub_follow_init(&ask_bench_follow_state);
    pub_marks_init(&ask_bench_marks_state);
    posting_alerts_init(&ask_bench_alerts_state);
    ask_bench_reset_kit(bench);
    bench->hide_blobs = false;
    memset(bench->blobs, 0, sizeof bench->blobs);
}

bool posting_ask_bench_open(posting_ask_bench *bench) {
    evwire_report report;
    evtest_config cfg = {.system_name = "posting", .subsystem = &ask_bench_subsystem,
                         .module = "editorial.posting_ask", .area = ask_bench_area,
                         .area_bytes = sizeof ask_bench_area, .scratch = ask_bench_scratch,
                         .shared = ask_bench_shared, .shared_count = 1u,
                         .scratch_bytes = sizeof ask_bench_scratch, .system_number = 1u};
    evtest_kit_config extra = {.journal = ask_bench_journal, .journal_bytes = sizeof ask_bench_journal,
                               .step_bytes = POSTING_ASK_BENCH_STEP, .inputs = ask_bench_inputs,
                               .input_count = sizeof ask_bench_inputs / sizeof ask_bench_inputs[0],
                               .blobs = ask_bench_lookup_blob, .blob_context = bench};
    memset(bench, 0, sizeof *bench);
    posting_ask_bench_reset_facts(bench);
    if (evtest_kit_open(&bench->kit, &cfg, &extra, &report) != EVTEST_OK) return false;
    open_channels();
    return true;
}

posting_ask_access *posting_ask_bench_access(void) { return &ask_bench_ask_state.access; }
posts_state *posting_ask_bench_posts(void) { return &ask_bench_posts_state; }
publications_book *posting_ask_bench_pubs(void) { return &ask_bench_pubs_state; }
drafting_state *posting_ask_bench_drafting(void) { return &ask_bench_drafting_state; }
rules_state *posting_ask_bench_rules(void) { return &ask_bench_rules_state; }
posting_content_state *posting_ask_bench_content(void) { return &ask_bench_content_state; }
schedule_state *posting_ask_bench_schedule(void) { return &ask_bench_schedule_state; }

void posting_ask_bench_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t num) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[12] = ask_bench_byte(num >> 24);
    out[13] = ask_bench_byte(num >> 16);
    out[14] = ask_bench_byte(num >> 8);
    out[15] = ask_bench_byte(num);
}

void posting_ask_bench_hex(const uint8_t *bytes, size_t len, char *out) {
    static const char digits[16] = "0123456789abcdef";
    for (size_t idx = 0; idx < len; idx++) {
        out[idx * 2u] = digits[(bytes[idx] >> 4) & 0x0Fu];
        out[idx * 2u + 1u] = digits[bytes[idx] & 0x0Fu];
    }
    out[len * 2u] = '\0';
}

void posting_ask_bench_put_blob(posting_ask_bench *bench, const unsigned char *data, uint32_t len,
                                uint8_t out_hash[EDITORIAL_HASH_BYTES]) {
    uint32_t slot = 0;
    uint32_t safe = len <= EDITORIAL_TEXT_MAX ? len : EDITORIAL_TEXT_MAX;
    const unsigned char empty[1] = {0};
    while (slot + 1u < POSTING_ASK_BENCH_BLOBS && bench->blobs[slot].used != 0) slot += 1u;
    rigor_require(sha256_of(safe > 0 && data != NULL ? data : empty, safe, out_hash));
    memcpy(bench->blobs[slot].hash, out_hash, EDITORIAL_HASH_BYTES);
    bench->blobs[slot].bytes = safe;
    bench->blobs[slot].used = 1u;
    if (safe > 0 && data != NULL) memcpy(bench->blobs[slot].data, data, safe);
}

void posting_ask_bench_corrupt_blob(posting_ask_bench *bench, uint32_t slot, unsigned char byte) {
    if (slot < POSTING_ASK_BENCH_BLOBS && bench->blobs[slot].bytes > 0) bench->blobs[slot].data[0] = byte;
}

evtest_rc posting_ask_bench_step(posting_ask_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = (POSTING_ASK_BENCH_START_UTC + bench->shift_s) * 1000000};
    if (bench->kit.journal_used + POSTING_ASK_BENCH_STEP > sizeof ask_bench_journal) bench->kit.journal_used = 0;
    return evtest_kit_step(&bench->kit, &event);
}

evtest_rc posting_ask_bench_set_editor(posting_ask_bench *bench, uint32_t person, uint8_t role) {
    editorial_posting_editor_set event = {.person = person, .role = role};
    return posting_ask_bench_step(bench, EDITORIAL_POSTING_EDITOR_SET, &event, sizeof event);
}

evtest_rc posting_ask_bench_set_approver(posting_ask_bench *bench, uint32_t person, uint8_t enabled) {
    editorial_posting_approver_set event = {.person = person, .enabled = enabled};
    return posting_ask_bench_step(bench, EDITORIAL_POSTING_APPROVER_SET, &event, sizeof event);
}

evtest_rc posting_ask_bench_ask_raw(posting_ask_bench *bench, const call_request *req, const unsigned char *tail,
                                    uint32_t tail_len) {
    uint32_t safe = tail_len <= CALL_ARGS_MAX ? tail_len : CALL_ARGS_MAX;
    uint32_t req_len = 0;
    if (!ask_bench_u32(sizeof *req, &req_len)) return EVTEST_ARG;
    memcpy(ask_bench_sent, req, req_len);
    if (safe > 0 && tail != NULL) memcpy(ask_bench_sent + req_len, tail, safe);
    evtest_rc stepped = posting_ask_bench_step(bench, EDITORIAL_CALL_ASKED, ask_bench_sent, req_len + safe);
    posting_ask_bench_guard_refusals(&bench->kit.bench, &ask_bench_posts_state, req->ticket.tool);
    return stepped;
}

evtest_rc posting_ask_bench_ask(posting_ask_bench *bench, const posting_ask_bench_call *call) {
    size_t len = call->args != NULL ? strlen(call->args) : 0;
    uint32_t args_bytes = 0;
    call_request req;
    if (!ask_bench_u32(len <= CALL_ARGS_MAX ? len : CALL_ARGS_MAX, &args_bytes)) return EVTEST_ARG;
    req = (call_request){.ticket = {.conn = call->conn != 0 ? call->conn : 11u, .person = call->person,
                                    .tool = call->tool, .caller = call->caller},
                         .starts = 100u, .address = {.system = 1u, .slot = EDITORIAL_SCOPE},
                         .args_bytes = args_bytes};
    return posting_ask_bench_ask_raw(bench, &req, (const unsigned char *)call->args, args_bytes);
}

uint32_t posting_ask_bench_count(const posting_ask_bench *bench, uint16_t kind) {
    uint32_t total = 0;
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench->kit.bench, idx, &head, &payload) && head.kind == kind) total += 1u;
    }
    return total;
}

static bool ask_bench_first(const posting_ask_bench *bench, uint16_t kind, ev_head *out_head,
                            const unsigned char **out_payload) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0; idx < count; idx++) {
        if (evtest_output(&bench->kit.bench, idx, out_head, out_payload) && out_head->kind == kind) return true;
    }
    return false;
}

bool posting_ask_bench_answer(const posting_ask_bench *bench, editorial_posting_answered *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!ask_bench_first(bench, EDITORIAL_POSTING_ANSWERED, &head, &payload) || head.len < sizeof *out) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}

bool posting_ask_bench_words(const posting_ask_bench *bench, char *out, size_t cap) {
    ev_head head;
    const unsigned char *payload = NULL;
    size_t bytes = 0;
    if (!ask_bench_first(bench, EDITORIAL_POSTING_ANSWERED, &head, &payload)) return false;
    bytes = head.len - sizeof(editorial_posting_answered);
    if (bytes >= cap) return false;
    memcpy(out, payload + sizeof(editorial_posting_answered), bytes);
    out[bytes] = '\0';
    return true;
}

bool posting_ask_bench_payload(const posting_ask_bench *bench, uint16_t kind, void *out, uint32_t len) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!ask_bench_first(bench, kind, &head, &payload) || head.len < len) return false;
    memcpy(out, payload, len);
    return true;
}

static void ask_bench_hold_pub(const posting_ask_bench_pub_spec *spec, const publications_record *record, posting_content_pub *held) {
    ask_bench_content_state.next_order += 1u;
    *held = (posting_content_pub){.due_utc = spec->due_utc, .revision = spec->revision, .channel = spec->channel,
                                  .state = spec->state, .wait_reason = spec->reason, .mode = spec->mode, .used = 1u,
                                  .order = ask_bench_content_state.next_order, .remote_id_bytes = record->remote_id_bytes};
    memcpy(held->pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(held->post_id, record->post_id, EDITORIAL_ID_BYTES);
}

bool posting_ask_bench_seed_pub(const posting_ask_bench_pub_spec *spec) {
    uint32_t slot = ask_bench_pubs_state.count;
    uint16_t remote_bytes = 0;
    publications_record *record = &ask_bench_pubs_state.records[slot];
    const char *remote = spec->remote_id == NULL ? "" : spec->remote_id;
    if (!ask_bench_u16(strlen(remote), &remote_bytes) || remote_bytes > EDITORIAL_REMOTE_ID_MAX) return false;
    *record = (publications_record){.due_utc = spec->due_utc, .revision = spec->revision, .channel = spec->channel,
                                    .state = spec->state, .reason = spec->reason, .mode = spec->mode,
                                    .remote_id_bytes = remote_bytes};
    posting_ask_bench_id(record->pub_id, 0x30u, spec->num);
    posting_ask_bench_id(record->post_id, 0x10u, spec->post);
    ask_bench_hold_pub(spec, record, &ask_bench_content_state.pubs[slot]);
    memcpy(ask_bench_pubs_state.remote_ids[slot], remote, remote_bytes);
    ask_bench_pubs_state.count = slot + 1u;
    posting_content_kit_sent_here(&ask_bench_content_state);
    return posting_pub_index_insert(ask_bench_pubs_state.index, record->pub_id, slot);
}

bool posting_ask_bench_due(const posting_ask_bench *bench, int64_t *out_due_utc) {
    ev_head head;
    const unsigned char *payload = NULL;
    editorial_schedule_wanted wanted;
    if (!ask_bench_first(bench, EDITORIAL_SCHEDULE_WANTED, &head, &payload) || head.len != sizeof wanted) return false;
    memcpy(&wanted, payload, sizeof wanted);
    *out_due_utc = wanted.due_utc;
    return true;
}

bool posting_ask_bench_seed_place(uint8_t channel, uint8_t kind, const char *value) {
    posting_route_ids *ids = &ask_bench_content_state.places.channel_route_ids[channel - 1u];
    size_t length = strlen(value);
    if (length > POSTING_ROUTE_ID_BYTES) return false;
    *ids = (posting_route_ids){.present = 1u, .count = 1u, .channel = channel};
    ids->items[0].kind = kind;
    memcpy(&ids->items[0].len, &length, 1);
    memcpy(ids->items[0].value, value, length);
    return true;
}

bool posting_ask_bench_copy(const posting_ask_bench *bench, uint16_t kind, void *dest, uint32_t room) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!ask_bench_first(bench, kind, &head, &payload) || head.len > room) return false;
    memcpy(dest, payload, head.len);
    return true;
}

bool posting_ask_bench_mark_approved(uint32_t slot) {
    posts_entry *entry = &ask_bench_posts_state.entries[slot];
    editorial_post_approved approved = {.revision = entry->revision, .person = 5u};
    ev_head head = {.kind = EDITORIAL_POST_APPROVED, .len = sizeof approved, .seq = 1u};
    static posting_content_approval found;
    memcpy(approved.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    if (!posting_content_kit_approve(&ask_bench_content_state, entry->post_id) ||
        !posting_content_approval_of(&ask_bench_content_state, entry->post_id, &found)) return false;
    memcpy(approved.content_hash, found.hash, EDITORIAL_HASH_BYTES);
    entry->hash_version = POSTS_HASH_V3;
    entry->state = EDITORIAL_POST_APPROVED_STATE;
    entry->approver = 5u;
    memcpy(entry->approved_hash, approved.content_hash, EDITORIAL_HASH_BYTES);
    return schedule_fold(&ask_bench_schedule_state, &head, &approved);
}

bool posting_ask_bench_audit(const posting_ask_bench *bench, editorial_posting_audited *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!ask_bench_first(bench, EDITORIAL_POSTING_AUDITED, &head, &payload) || head.len != sizeof *out) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}

bool posting_ask_bench_cleared(const posting_ask_bench *bench, editorial_desk_cleared *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!ask_bench_first(bench, EDITORIAL_DESK_CLEARED, &head, &payload) || head.len != sizeof *out) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}

bool posting_ask_bench_shown(const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t out_hash[EDITORIAL_HASH_BYTES]) {
    static const posting_ask_facts facts = {.posts = &ask_bench_posts_state, .pubs = &ask_bench_pubs_state, .drafting = &ask_bench_drafting_state,
                                            .rules = &ask_bench_rules_state, .content = &ask_bench_content_state,
                                            .schedule = &ask_bench_schedule_state, .week_batch = &ask_bench_week_state,
                                            .follow = &ask_bench_follow_state, .marks = &ask_bench_marks_state, .alerts = &ask_bench_alerts_state};
    const posts_entry *entry = posts_find(&ask_bench_posts_state, post_id);
    const posting_ask_outlook *after;
    if (entry == NULL) return false;
    after = posting_ask_after_approve(&facts, &ask_bench_judge_room, entry, (int64_t)POSTING_ASK_BENCH_START_UTC * 1000000);
    return approval_words_sheet_hash(&after->post, &ask_bench_judge_room.gate.approval, out_hash);
}

static bool ask_bench_seed_content(const editorial_post_drafted *fact, const char *text, uint8_t *out_hash) {
    if (!posting_content_kit_event(&ask_bench_content_state, fact->event_id, fact->event_start_utc) ||
        !posting_content_kit_post(&ask_bench_content_state, fact, text)) return false;
    return out_hash == NULL || posting_ask_bench_shown(fact->post_id, out_hash);
}

bool posting_ask_bench_seed_post(const posting_ask_bench_post_spec *spec, uint8_t out_hash[EDITORIAL_HASH_BYTES]) {
    editorial_post_drafted fact = {.event_start_utc = spec->start_utc, .revision = 1u, .channel = spec->channel,
                                   .brand = 1u, .origin = EDITORIAL_ORIGIN_SYSTEM, .lang = {'e', 'n'}};
    uint16_t text_len = 0;
    uint32_t total = 0;
    ev_head head = {.kind = EDITORIAL_POST_DRAFTED, .seq = spec->num,
                    .time_us = (int64_t)POSTING_ASK_BENCH_START_UTC * 1000000};
    if (!ask_bench_u16(strlen(spec->text), &text_len) || !ask_bench_u32(sizeof fact + text_len, &total)) return false;
    posting_ask_bench_id(fact.post_id, 0x10u, spec->num);
    posting_ask_bench_id(fact.event_id, 0x20u, spec->num);
    fact.text_bytes = text_len;
    head.len = total;
    memcpy(ask_bench_seed_buf, &fact, sizeof fact);
    if (text_len > 0) memcpy(ask_bench_seed_buf + sizeof fact, spec->text, text_len);
    if (!posts_fold(&ask_bench_posts_state, &head, ask_bench_seed_buf)) return false;
    return ask_bench_seed_content(&fact, spec->text, out_hash);
}

bool posting_ask_bench_approval_hash(uint32_t slot, uint8_t out_hash[EDITORIAL_HASH_BYTES]) {
    const posts_entry *entry = &ask_bench_posts_state.entries[slot];
    posting_content_post *post = &ask_bench_content_state.posts[slot];
    if (memcmp(post->post_id, entry->post_id, EDITORIAL_ID_BYTES) != 0) return false;
    post->image_count = entry->image_count;
    memcpy(post->images, entry->images, EDITORIAL_IMAGES_BYTES);
    return posting_ask_bench_shown(entry->post_id, out_hash);
}

bool posting_ask_bench_seed_event_cut(const uint8_t event_id[EDITORIAL_ID_BYTES], uint16_t cut_mask) {
    for (size_t idx = 0; idx < DRAFTING_EVENTS_CAP; idx++) {
        if (ask_bench_drafting_state.events[idx].used != 0) continue;
        memcpy(ask_bench_drafting_state.events[idx].event_id, event_id, EDITORIAL_ID_BYTES);
        ask_bench_drafting_state.events[idx].cut_fields = cut_mask;
        ask_bench_drafting_state.events[idx].has_content = 1u;
        ask_bench_drafting_state.events[idx].used = 1u;
        return true;
    }
    return false;
}

bool posting_ask_bench_records_valid(const posting_ask_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) return false;
        if (evcat_entry(&editorial_catalog, head.kind) == NULL) return false;
    }
    return true;
}
week_batch_state *posting_ask_bench_week_batch(void) { return &ask_bench_week_state; }
pub_follow_state *posting_ask_bench_follow(void) { return &ask_bench_follow_state; }
posting_alerts_state *posting_ask_bench_alerts(void) { return &ask_bench_alerts_state; }
pub_marks_state *posting_ask_bench_marks(void) { return &ask_bench_marks_state; }
