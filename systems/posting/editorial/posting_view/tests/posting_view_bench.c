#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"
#include "systems/posting/editorial/posting_watch/posting_watch.h"

#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "lib/view/rows/rows.h"

static posts_state view_bench_posts_state;
static publications_book view_bench_pubs_state;
static drafting_state view_bench_drafting_state;
static posting_alerts_state view_bench_alerts_state;
static pub_marks_state view_bench_marks_state;
static pub_follow_state view_bench_follow_state;
static posting_content_state view_bench_content_state;
static rules_state view_bench_rules_state;
static week_batch_state view_bench_week_batch_state;
static schedule_state view_bench_schedule_state;
static posting_facts_state view_bench_view_state;
static posting_setup_state view_bench_owners_state;
static posting_ask_access view_bench_access_state;
static _Alignas(16) unsigned char view_bench_area[POSTING_VIEW_BENCH_AREA];
static _Alignas(16) unsigned char view_bench_journal[POSTING_VIEW_BENCH_JOURNAL];
static _Alignas(16) unsigned char view_bench_scratch[sizeof(posting_view_scratch) * 2u];
static _Alignas(8) unsigned char view_bench_sent[EDITORIAL_POSTING_ANSWERED_BYTES + EDITORIAL_POSTING_TAIL_MAX];

static const ev_selector view_stub_posts_sel[] = {{.name = "editorial.posts", .bytes = sizeof(posts_state)}};
static const ev_selector view_stub_pubs_sel[] = {{.name = "editorial.publications", .bytes = sizeof(publications_book)}};
static const ev_selector view_stub_draft_sel[] = {{.name = "editorial.drafting", .bytes = sizeof(drafting_state)}};
static const ev_selector view_stub_alerts_sel[] = {{.name = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)}};
static const ev_selector view_stub_marks_sel[] = {{.name = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)}};
static const ev_selector view_stub_follow_sel[] = {{.name = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)}};
static const ev_selector view_stub_content_sel[] = {{.name = "posting.content", .bytes = sizeof(posting_content_state)}};
static const ev_selector view_stub_rules_sel[] = {{.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_selector view_stub_week_sel[] = {{.name = "editorial.week_batch", .bytes = sizeof(week_batch_state)}};
static const ev_selector view_stub_schedule_sel[] = {{.name = "editorial.schedule", .bytes = sizeof(schedule_state)}};
static const ev_selector view_stub_owners_sel[] = {{.name = "editorial.setup_owners", .bytes = sizeof(posting_setup_state)}};
static const ev_selector view_stub_access_sel[] = {{.name = "editorial.posting_access", .bytes = sizeof(posting_ask_access)}};

static const ev_module view_stub_posts = {
    .name = "editorial.posts", .selectors = view_stub_posts_sel, .selector_count = 1, .state_bytes = sizeof(posts_state)};
static const ev_module view_stub_pubs = {
    .name = "editorial.publications", .selectors = view_stub_pubs_sel, .selector_count = 1,
    .state_bytes = sizeof(publications_book)};
static const ev_module view_stub_draft = {
    .name = "editorial.drafting", .selectors = view_stub_draft_sel, .selector_count = 1,
    .state_bytes = sizeof(drafting_state)};
static const ev_module view_stub_alerts = {
    .name = "editorial.posting_alerts", .selectors = view_stub_alerts_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_alerts_state)};
static const ev_module view_stub_marks = {
    .name = "editorial.pub_marks", .selectors = view_stub_marks_sel, .selector_count = 1,
    .state_bytes = sizeof(pub_marks_state)};
static const ev_module view_stub_follow = {
    .name = "editorial.pub_follow", .selectors = view_stub_follow_sel, .selector_count = 1,
    .state_bytes = sizeof(pub_follow_state)};
static const ev_module view_stub_content = {
    .name = "posting.content", .selectors = view_stub_content_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_content_state)};
static const ev_module view_stub_rules = {
    .name = "editorial.rules", .selectors = view_stub_rules_sel, .selector_count = 1,
    .state_bytes = sizeof(rules_state)};
static const ev_module view_stub_week = {
    .name = "editorial.week_batch", .selectors = view_stub_week_sel, .selector_count = 1,
    .state_bytes = sizeof(week_batch_state)};
static const ev_module view_stub_schedule = {
    .name = "editorial.schedule", .selectors = view_stub_schedule_sel, .selector_count = 1,
    .state_bytes = sizeof(schedule_state)};
static const ev_module view_stub_owners = {
    .name = "editorial.setup_owners", .selectors = view_stub_owners_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_setup_state)};
static const ev_module view_stub_access = {
    .name = "editorial.posting_access", .selectors = view_stub_access_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_ask_access)};

static const ev_instance view_bench_instances[] = {
    {.module = &posting_view_module},
    {.module = &posting_watch_module},
    {.module = &posting_facts_module, .state = &view_bench_view_state, .state_bytes = sizeof view_bench_view_state},
    {.module = &view_stub_posts, .state = &view_bench_posts_state, .state_bytes = sizeof view_bench_posts_state},
    {.module = &view_stub_pubs, .state = &view_bench_pubs_state, .state_bytes = sizeof view_bench_pubs_state},
    {.module = &view_stub_draft, .state = &view_bench_drafting_state, .state_bytes = sizeof view_bench_drafting_state},
    {.module = &view_stub_alerts, .state = &view_bench_alerts_state, .state_bytes = sizeof view_bench_alerts_state},
    {.module = &view_stub_marks, .state = &view_bench_marks_state, .state_bytes = sizeof view_bench_marks_state},
    {.module = &view_stub_follow, .state = &view_bench_follow_state, .state_bytes = sizeof view_bench_follow_state},
    {.module = &view_stub_rules, .state = &view_bench_rules_state, .state_bytes = sizeof view_bench_rules_state},
    {.module = &view_stub_week, .state = &view_bench_week_batch_state, .state_bytes = sizeof view_bench_week_batch_state},
    {.module = &view_stub_schedule, .state = &view_bench_schedule_state, .state_bytes = sizeof view_bench_schedule_state},
    {.module = &view_stub_owners, .state = &view_bench_owners_state, .state_bytes = sizeof view_bench_owners_state},
    {.module = &view_stub_access, .state = &view_bench_access_state, .state_bytes = sizeof view_bench_access_state},
};

static const ev_instance view_bench_shared[] = {
    {.module = &view_stub_content, .state = &view_bench_content_state,
     .state_bytes = sizeof view_bench_content_state},
};

static const ev_subsystem view_bench_subsystem = {
    .name = "editorial", .catalog = &editorial_catalog, .instances = view_bench_instances,
    .instance_count = sizeof view_bench_instances / sizeof view_bench_instances[0],
};

static const ev_kind_ref view_bench_inputs[] = {
    {EDITORIAL_POSTING_ANSWERED, &editorial_posting_answered_entry},
};

static uint8_t view_bench_byte(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t out;
    memcpy(&out, &masked, sizeof out);
    return out;
}

static bool view_bench_u16(size_t value, uint16_t *out) {
    if (value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool view_bench_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static void view_bench_reset_states(void) {
    posts_init(&view_bench_posts_state);
    memset(&view_bench_pubs_state, 0, sizeof view_bench_pubs_state);
    drafting_init(&view_bench_drafting_state);
    posting_alerts_init(&view_bench_alerts_state);
    pub_marks_init(&view_bench_marks_state);
    pub_follow_init(&view_bench_follow_state);
    memset(&view_bench_content_state, 0, sizeof view_bench_content_state);
    rules_state_init(&view_bench_rules_state);
    week_batch_init(&view_bench_week_batch_state);
    schedule_init(&view_bench_schedule_state);
    memset(&view_bench_view_state, 0, sizeof view_bench_view_state);
    memset(&view_bench_owners_state, 0, sizeof view_bench_owners_state);
    memset(&view_bench_access_state, 0, sizeof view_bench_access_state);
}

void posting_view_bench_reset_facts(posting_view_bench *bench) {
    view_bench_reset_states();
    bench->kit.journal_used = 0;
    bench->kit.bench.next_seq = 1u;
    memset(view_bench_area, 0, bench->kit.bench.output_bytes);
    bench->kit.bench.outputs = 0;
    bench->kit.bench.output_bytes = 0;
    bench->kit.spoiled = false;
    bench->rendered[0] = '\0';
    bench->rendered_len = 0;
    bench->is_error = 0;
}

bool posting_view_bench_open(posting_view_bench *bench) {
    evwire_report report;
    evtest_config cfg = {.system_name = "posting", .subsystem = &view_bench_subsystem,
                         .shared = view_bench_shared, .shared_count = 1u, .foreign = &posting_foreign,
                         .module = "editorial.posting_view", .area = view_bench_area,
                         .area_bytes = sizeof view_bench_area, .scratch = view_bench_scratch,
                         .scratch_bytes = sizeof view_bench_scratch, .system_number = 1u};
    evtest_kit_config extra = {.journal = view_bench_journal, .journal_bytes = sizeof view_bench_journal,
                               .step_bytes = POSTING_VIEW_BENCH_STEP, .inputs = view_bench_inputs,
                               .input_count = 1};
    memset(bench, 0, sizeof *bench);
    posting_view_bench_reset_facts(bench);
    return evtest_kit_open(&bench->kit, &cfg, &extra, &report) == EVTEST_OK;
}

posts_state *posting_view_bench_posts(void) { return &view_bench_posts_state; }
publications_book *posting_view_bench_pubs(void) { return &view_bench_pubs_state; }
drafting_state *posting_view_bench_drafting(void) { return &view_bench_drafting_state; }
posting_alerts_state *posting_view_bench_alerts(void) { return &view_bench_alerts_state; }
pub_marks_state *posting_view_bench_marks(void) { return &view_bench_marks_state; }
pub_follow_state *posting_view_bench_follow(void) { return &view_bench_follow_state; }
posting_content_state *posting_view_bench_content(void) { return &view_bench_content_state; }
rules_state *posting_view_bench_rules(void) { return &view_bench_rules_state; }
week_batch_state *posting_view_bench_week_batch(void) { return &view_bench_week_batch_state; }
schedule_state *posting_view_bench_schedule(void) { return &view_bench_schedule_state; }

static bool view_bench_u8(size_t value, uint8_t *out) {
    if (value > UINT8_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool posting_view_bench_seed_owner(uint32_t person, const char *email) {
    size_t email_len = email != NULL ? strlen(email) : 0u;
    uint8_t stored_len = 0u;
    posting_setup_person *record;
    if (person == 0u || person > POSTING_SETUP_PEOPLE_CAP || email_len < POSTING_SETUP_OWNER_EMAIL_MIN ||
        email_len > POSTING_SETUP_EMAIL_MAX || !view_bench_u8(email_len, &stored_len)) return false;
    memset(&view_bench_owners_state, 0, sizeof view_bench_owners_state);
    view_bench_owners_state.owner_count = 1u;
    view_bench_owners_state.owner_bytes[0] = stored_len;
    memcpy(view_bench_owners_state.owner_emails, email, email_len);
    record = &view_bench_owners_state.people[person - 1u];
    record->number = person;
    record->active = 1u;
    record->email_bytes = stored_len;
    memcpy(record->email, email, email_len);
    return true;
}

bool posting_view_bench_fold_summary(posting_view_bench *bench, const mail_waiting_for_posting *summary) {
    evtest_event event;
    if (bench == NULL || summary == NULL) return false;
    event = (evtest_event){.kind = POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING, .len = sizeof *summary,
                           .payload = summary, .time_us = POSTING_VIEW_BENCH_BASE_US, .stored = true};
    return evtest_kit_fold(&bench->kit, &event) == EVTEST_OK;
}

const posting_facts_state *posting_view_bench_state(void) { return &view_bench_view_state; }

void posting_view_bench_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t num) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[12] = view_bench_byte(num >> 24);
    out[13] = view_bench_byte(num >> 16);
    out[14] = view_bench_byte(num >> 8);
    out[15] = view_bench_byte(num);
}

void posting_view_bench_hex(const uint8_t *bytes, size_t len, char *out) {
    static const char digits[16] = "0123456789abcdef";
    for (size_t idx = 0; idx < len; idx++) {
        out[idx * 2u] = digits[(bytes[idx] >> 4) & 0x0Fu];
        out[idx * 2u + 1u] = digits[bytes[idx] & 0x0Fu];
    }
    out[len * 2u] = '\0';
}

void posting_view_bench_seed_post(const posting_view_bench_post_spec *spec) {
    uint32_t slot = view_bench_posts_state.count;
    posts_entry *entry;
    uint16_t text_len = 0;
    if (slot >= POSTS_CAP || spec->text == NULL) return;
    if (!view_bench_u16(strlen(spec->text), &text_len) || text_len > EDITORIAL_TEXT_MAX) return;
    entry = &view_bench_posts_state.entries[slot];
    *entry = (posts_entry){.event_start_utc = spec->event_start_utc, .created_us = spec->stamp_us,
                           .updated_us = spec->stamp_us, .revision = 1u,
                           .channel = spec->channel, .brand = 1u, .state = spec->state,
                           .lang = {'e', 'n'}, .text_bytes = text_len};
    posting_view_bench_id(entry->post_id, 0x10u, spec->num);
    posting_view_bench_id(entry->event_id, 0x20u, spec->num);
    if (text_len > 0) memcpy(view_bench_posts_state.texts[slot], spec->text, text_len);
    view_bench_posts_state.count += 1u;
}

void posting_view_bench_seed_pub(const posting_view_bench_pub_spec *spec) {
    uint32_t slot = view_bench_pubs_state.count;
    publications_record *rec;
    uint16_t url_len = 0;
    size_t raw_len = spec->url != NULL ? strlen(spec->url) : 0;
    if (slot >= PUBLICATIONS_CAP || !view_bench_u16(raw_len, &url_len) || url_len > EDITORIAL_URL_MAX) return;
    rec = &view_bench_pubs_state.records[slot];
    *rec = (publications_record){.revision = 1u, .channel = spec->channel, .state = spec->state,
                                 .reason = spec->reason, .changed_us = spec->stamp_us, .url_bytes = url_len};
    posting_view_bench_id(rec->post_id, 0x10u, spec->num);
    posting_view_bench_id(rec->pub_id, 0x30u, spec->num);
    if (url_len > 0) memcpy(view_bench_pubs_state.urls[slot], spec->url, url_len);
    view_bench_pubs_state.count += 1u;
}

void posting_view_bench_seed_cut(const uint8_t event_id[EDITORIAL_ID_BYTES], uint16_t cut_mask) {
    for (size_t idx = 0; idx < DRAFTING_EVENTS_CAP; idx++) {
        if (view_bench_drafting_state.events[idx].used != 0) continue;
        memcpy(view_bench_drafting_state.events[idx].event_id, event_id, EDITORIAL_ID_BYTES);
        view_bench_drafting_state.events[idx].cut_fields = cut_mask;
        view_bench_drafting_state.events[idx].has_content = 1u;
        view_bench_drafting_state.events[idx].used = 1u;
        return;
    }
}

static bool view_bench_first(const posting_view_bench *bench, uint16_t kind, ev_head *out_head,
                             const unsigned char **out_payload) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0; idx < count; idx++) {
        if (evtest_output(&bench->kit.bench, idx, out_head, out_payload) && out_head->kind == kind) return true;
    }
    return false;
}

static void view_bench_decode_reply(posting_view_bench *bench) {
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply reply;
    core_buf_t out_buf;
    bench->rendered[0] = '\0';
    bench->rendered_len = 0;
    bench->is_error = 0;
    if (!view_bench_first(bench, EDITORIAL_CALL_REPLY, &head, &payload) || head.len < CALL_REPLY_BYTES) return;
    memcpy(&reply, payload, sizeof reply);
    bench->is_error = reply.is_error;
    (void)core_buf_init(&out_buf, bench->rendered, sizeof bench->rendered - 1u);
    if (rows_render(payload + CALL_REPLY_BYTES, head.len - CALL_REPLY_BYTES, &out_buf) == ROWS_RENDERED) {
        bench->rendered_len = out_buf.len;
        bench->rendered[out_buf.len] = '\0';
    }
}

evtest_rc posting_view_bench_render(posting_view_bench *bench, const editorial_posting_answered *answer,
                                    const void *tail, uint32_t tail_len) {
    uint32_t safe = tail_len <= EDITORIAL_POSTING_TAIL_MAX ? tail_len : EDITORIAL_POSTING_TAIL_MAX;
    uint32_t fixed_len = 0;
    evtest_event event;
    evtest_rc status;
    if (!view_bench_u32(sizeof *answer, &fixed_len)) return EVTEST_ARG;
    memcpy(view_bench_sent, answer, fixed_len);
    if (safe > 0 && tail != NULL) memcpy(view_bench_sent + fixed_len, tail, safe);
    event = (evtest_event){.kind = EDITORIAL_POSTING_ANSWERED, .len = fixed_len + safe,
                           .payload = view_bench_sent, .time_us = POSTING_VIEW_BENCH_BASE_US};
    if (bench->kit.journal_used + POSTING_VIEW_BENCH_STEP > sizeof view_bench_journal) bench->kit.journal_used = 0;
    status = evtest_kit_step(&bench->kit, &event);
    view_bench_decode_reply(bench);
    return status;
}

uint32_t posting_view_bench_count(const posting_view_bench *bench, uint16_t kind) {
    uint32_t total = 0;
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench->kit.bench, idx, &head, &payload) && head.kind == kind) total += 1u;
    }
    return total;
}

bool posting_view_bench_blob(const posting_view_bench *bench, const unsigned char **bytes, uint32_t *len) {
    ev_head head;
    const unsigned char *payload = NULL;
    io_blob_part part;
    if (!view_bench_first(bench, EDITORIAL_IO_BLOB_PART, &head, &payload) || head.len < IO_BLOB_PART_BYTES) {
        return false;
    }
    memcpy(&part, payload, sizeof part);
    if (head.len < IO_BLOB_PART_BYTES + part.bytes) return false;
    *bytes = payload + IO_BLOB_PART_BYTES;
    *len = part.bytes;
    return true;
}

bool posting_view_bench_records_valid(const posting_view_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) return false;
        if (evcat_entry(&editorial_catalog, head.kind) == NULL) return false;
    }
    return true;
}
