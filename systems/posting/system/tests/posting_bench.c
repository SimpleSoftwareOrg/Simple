#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "rt/require.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/tests/posting_bench.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/posting/system/tests/posting_bench_approval.h"
#include "systems/posting/system/tests/posting_bench_rows.h"

static _Alignas(8) unsigned char bench_area[POSTING_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_scratch[POSTING_BENCH_SCRATCH_BYTES];
static _Alignas(8) unsigned char bench_payload[EDITORIAL_DRAFT_WANTED_BYTES + EDITORIAL_TEXT_MAX];

static int64_t bench_time_us(posting_bench *bench) {
    ports_wall_time_t wall;
    if (simclock_wall_now(&bench->clock, &wall) != PORTS_WALL_OK) return INT64_MIN;
    return wall.sec * 1000000 + (int64_t)wall.ms * 1000;
}

static const ev_subsystem bench_venue_subsystems[] = {
    {.name = "calendar", .catalog = &calendar_catalog, .instances = NULL, .instance_count = 0},
    {.name = "people", .catalog = &people_catalog, .instances = NULL, .instance_count = 0},
};

static const ev_kind_ref bench_venue_inputs[] = {
    {CALENDAR_EVENT_SET, &calendar_event_set_entry},
    {CALENDAR_EVENT_NAMED, &calendar_event_named_entry},
    {CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry},
    {CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry},
    {CALENDAR_EVENT_CONTENT_SET, &calendar_event_content_set_entry},
    {CALENDAR_EVENT_TICKETS_SET, &calendar_event_tickets_set_entry},
    {CALENDAR_EVENT_IMAGES_SET, &calendar_event_images_set_entry},
    {PEOPLE_ADDED, &people_added_entry},
    {PEOPLE_EMAIL_SET, &people_email_set_entry},
    {PEOPLE_REMOVED, &people_removed_entry},
    {PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry},
};

static const ev_system bench_venue_stub = {
    .name = "venue_stub",
    .subsystems = bench_venue_subsystems,
    .subsystem_count = 2,
    .inputs = bench_venue_inputs,
    .input_count = sizeof bench_venue_inputs / sizeof bench_venue_inputs[0],
    .step_bytes = 65536,
    .inbox_bytes = 32768,
    .inbox_inputs = 8,
};

static void posting_bench_front_noop(const ev_view *view, const ev_head *head,
                                     const unsigned char *payload, ev_out *out) {
    (void)view; (void)head; (void)payload; (void)out;
}

static const ev_entry *const bench_front_entries[] = {
    &call_request_7_entry, &endpoints_verdict_entry, &call_reply_entry, &declare_row_entry};
static const ev_catalog *const bench_front_libs[] = {&call_library, &endpoints_library, &declare_library};
static const ev_catalog bench_front_catalog = {
    .name = "frontstub.mcp", .scope = 1, .entries = bench_front_entries, .entry_count = 4,
    .libraries = bench_front_libs, .library_count = 3};
static const ev_emit bench_front_emits[] = {
    {.kind = 4096, .most = 1, .entry = &call_request_7_entry},
    {.kind = 4097, .most = 1, .entry = &endpoints_verdict_entry}};
static const ev_handler bench_front_handlers[] = {
    {.kind = 4098, .least = sizeof(call_reply), .entry = &call_reply_entry, .handle = posting_bench_front_noop},
    {.kind = 4099, .least = sizeof(declare_row), .entry = &declare_row_entry, .handle = posting_bench_front_noop},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = posting_bench_front_noop, .emits = bench_front_emits, .emit_count = 2}};
static const ev_module bench_front_mod = {
    .name = "mcp.standin", .handlers = bench_front_handlers, .handler_count = 3};
static const ev_instance bench_front_inst[] = {{.module = &bench_front_mod}};
static const ev_subsystem bench_front_sub[] = {
    {.name = "mcp", .catalog = &bench_front_catalog, .instances = bench_front_inst, .instance_count = 1}};
static const ev_system bench_front_stub = {
    .name = "frontstub", .subsystems = bench_front_sub, .subsystem_count = 1,
    .step_bytes = 262144, .inbox_bytes = 0, .inbox_inputs = 0};

static const ev_subsystem bench_inbox_sub[] = {
    {.name = "mail", .catalog = &mail_catalog, .instances = NULL, .instance_count = 0}};
static const ev_kind_ref bench_inbox_inputs[] = {
    {MAIL_WAITING_FOR_POSTING, &mail_waiting_for_posting_entry}};
static const ev_system bench_inbox_stub = {
    .name = "inbox_stub", .subsystems = bench_inbox_sub, .subsystem_count = 1,
    .inputs = bench_inbox_inputs, .input_count = 1,
    .step_bytes = 65536, .inbox_bytes = 65536, .inbox_inputs = 1};

static const ev_route bench_routes[] = {
    {1, CALENDAR_EVENT_SET, 0, POSTING_FOREIGN_CALENDAR_EVENT_SET, &calendar_event_set_entry, false},
    {1, CALENDAR_EVENT_NAMED, 0, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, &calendar_event_named_entry, false},
    {1, CALENDAR_EVENT_SLUGGED, 0, POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry, false},
    {1, CALENDAR_EVENT_REMOVED, 0, POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry, false},
    {1, CALENDAR_EVENT_CONTENT_SET, 0, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET,
     &calendar_event_content_set_entry, false},
    {1, CALENDAR_EVENT_TICKETS_SET, 0, POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
     &calendar_event_tickets_set_entry, false},
    {1, CALENDAR_EVENT_IMAGES_SET, 0, POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
     &calendar_event_images_set_entry, false},
    {2, 4096, 0, POSTING_FOREIGN_CALL_REQUEST_7, &call_request_7_entry, false},
    {2, 4097, 0, POSTING_FOREIGN_ENDPOINTS_VERDICT, &endpoints_verdict_entry, false},
    {0, EDITORIAL_CALL_REPLY, 2, 4098, &call_reply_entry, false},
    {0, EDITORIAL_DECLARE_ROW, 2, 4099, &declare_row_entry, false},
    {0, CHANNELS_CALL_REPLY, 2, 4098, &call_reply_entry, false},
    {0, CHANNELS_DECLARE_ROW, 2, 4099, &declare_row_entry, false},
    {0, ASSIST_CALL_REPLY, 2, 4098, &call_reply_entry, false},
    {0, ASSIST_DECLARE_ROW, 2, 4099, &declare_row_entry, false},
    {1, PEOPLE_ADDED, 0, POSTING_FOREIGN_PEOPLE_ADDED, &people_added_entry, false},
    {1, PEOPLE_EMAIL_SET, 0, POSTING_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry, false},
    {1, PEOPLE_REMOVED, 0, POSTING_FOREIGN_PEOPLE_REMOVED, &people_removed_entry, false},
    {1, PEOPLE_OWNERS_SEEDED, 0, POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry, false},
    {3, MAIL_WAITING_FOR_POSTING, 0, POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING, &mail_waiting_for_posting_entry, false},
};

static void reset_bench_clock(posting_bench *bench) {
    bench->area = (evstep_area){.bytes = bench_area, .used = 0, .cap = sizeof bench_area};
    simclock_init(&bench->clock, 1000u);
    simclock_wall_set(&bench->clock, POSTING_BENCH_START_UTC, 0u);
    bench->next_seq = 1u;
    bench->next_origin_seq = 1u;
}

bool posting_bench_open(posting_bench *bench, evwire_mode mode, evwire_report *report) {
    evplan_args args;
    memset(bench, 0, sizeof *bench);
    memset(bench_area, 0, sizeof bench_area);
    memset(bench_scratch, 0, sizeof bench_scratch);
    bench->systems[0] = &posting_system;
    bench->systems[1] = &bench_venue_stub;
    bench->systems[2] = &bench_front_stub;
    bench->systems[3] = &bench_inbox_stub;
    bench->application = (ev_application){
        .name = "posting_bench", .systems = bench->systems, .system_count = 4,
        .routes = bench_routes, .route_count = sizeof bench_routes / sizeof bench_routes[0]};
    args = (evplan_args){.application = &bench->application, .mode = mode,
                         .tables = {.kinds = bench->kinds, .kind_cap = POSTING_BENCH_KINDS,
                                    .refs = bench->refs, .ref_cap = POSTING_BENCH_REFS,
                                    .instances = bench->instances, .instance_cap = POSTING_BENCH_INSTANCES}};
    if (evplan_build(&bench->plan, &args, report) != EVPLAN_OK) return false;
    reset_bench_clock(bench);
    return true;
}

static bool bench_has_part(const posting_bench_part *parts, size_t count, const void *bytes) {
    for (size_t index = 0; index < count; index++) {
        if (parts[index].bytes == bytes) return true;
    }
    return false;
}

size_t posting_bench_parts(posting_bench *bench, posting_bench_part *parts, size_t cap) {
    size_t count = 3u;
    if (cap < count) return 0u;
    parts[0] = (posting_bench_part){.bytes = bench, .size = sizeof *bench};
    parts[1] = (posting_bench_part){.bytes = bench_area, .size = sizeof bench_area};
    parts[2] = (posting_bench_part){.bytes = bench_scratch, .size = sizeof bench_scratch};
    for (size_t index = 0; index < POSTING_BENCH_INSTANCES; index++) {
        const evplan_instance *instance = &bench->instances[index];
        if (instance->module == NULL || instance->state == NULL || instance->module->state_bytes == 0u) continue;
        if (bench_has_part(parts, count, instance->state)) continue;
        if (count == cap) return 0u;
        parts[count] = (posting_bench_part){.bytes = instance->state, .size = instance->module->state_bytes};
        count += 1u;
    }
    return count;
}

static void collect_records(posting_bench *bench, uint32_t start, uint32_t total) {
    uint32_t offset = start;
    uint32_t end = start + total;
    rawfile_record rec;
    bench->record_count = 0;
    while (offset < end && rawfile_parse(bench->area.bytes + offset, end - offset, offset, &rec)) {
        posting_bench_note_row(bench, &rec);
        if (offset > start && bench->record_count < POSTING_BENCH_RECORDS_MAX) {
            bench->records[bench->record_count] = (posting_bench_record){.head = rec.head, .payload = rec.payload};
            bench->record_count++;
        }
        offset += rec.size;
    }
}

static evstep_rc run_input(posting_bench *bench, const evstep_input *input) {
    evstep_engine engine = {.plan = &bench->plan, .scratch = bench_scratch,
                            .scratch_bytes = sizeof bench_scratch, .check_states = false};
    evstep_result result;
    evstep_rc status = evstep_run(&engine, input, &bench->area, &result);
    if (status == EVSTEP_DONE || status == EVSTEP_REFUSED) {
        bench->next_seq = result.next_seq;
        if (input->origin != NULL) bench->next_origin_seq += 1u;
        collect_records(bench, result.start, result.bytes);
    }
    return status;
}

static evstep_rc step_own(posting_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evstep_input input = {.system = 0, .stored = false, .origin = NULL,
                          .head = {.len = len, .kind = kind, .seq = bench->next_seq,
                                   .time_us = bench_time_us(bench)},
                          .payload = payload};
    return run_input(bench, &input);
}

static evstep_rc step_routed(posting_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    uint16_t from_system = kind == POSTING_FOREIGN_CALL_REQUEST_7 ? 3u :
                           (kind == POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING ? 4u : 2u);
    rawfile_origin origin = {.system = from_system, .seq = bench->next_origin_seq};
    evstep_input input = {.system = 0, .stored = false, .origin = &origin,
                          .head = {.len = len, .kind = kind, .seq = bench->next_seq,
                                   .time_us = bench_time_us(bench)},
                          .payload = payload};
    return run_input(bench, &input);
}

static evstep_rc accept_declared(posting_bench *bench) {
    evstep_rc status = EVSTEP_DONE;
    for (uint32_t index = 0; index < bench->declared_count && status == EVSTEP_DONE; index++) {
        const endpoints_verdict verdict = posting_bench_accepted(&bench->declared[index]);
        status = step_routed(bench, POSTING_FOREIGN_ENDPOINTS_VERDICT, &verdict, sizeof verdict);
    }
    bench->declared_count = 0;
    return status;
}

evstep_rc posting_bench_step(posting_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    const evstep_rc accepted = accept_declared(bench);
    return accepted == EVSTEP_DONE ? step_own(bench, kind, payload, len) : accepted;
}

evstep_rc posting_bench_routed(posting_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    const evstep_rc accepted = accept_declared(bench);
    return accepted == EVSTEP_DONE ? step_routed(bench, kind, payload, len) : accepted;
}

bool posting_bench_restart(posting_bench *bench) {
    uint32_t offset = 0;
    uint64_t starts = 2u;
    rawfile_record rec;
    ev_head head;
    ev_started started;
    evplan_clear_states(&bench->plan, 0);
    bench->declared_count = 0;
    while (offset < bench->area.used) {
        if (!rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) return false;
        if (rec.head.kind == EV_KIND_STARTED) starts += 1u;
        head = evstep_head_of(&rec);
        evstep_fold(&bench->plan, 0, &head, rec.payload);
        offset += rec.size;
    }
    if (offset != bench->area.used) return false;
    started.starts = starts;
    return posting_bench_step(bench, EV_KIND_STARTED, &started, sizeof started) == EVSTEP_DONE;
}

uint32_t posting_bench_count_kind(const posting_bench *bench, uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < bench->record_count; index++) {
        if (bench->records[index].head.kind == kind) found++;
    }
    return found;
}

const posting_bench_record *posting_bench_first_kind(const posting_bench *bench, uint16_t kind) {
    for (uint32_t index = 0; index < bench->record_count; index++) {
        if (bench->records[index].head.kind == kind) return &bench->records[index];
    }
    return NULL;
}

const posts_state *posting_bench_posts(const posting_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "editorial.posts");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

const publications_book *posting_bench_pubs(const posting_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "editorial.publications");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

const pub_marks_state *posting_bench_marks(const posting_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "editorial.pub_marks");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

const schedule_state *posting_bench_schedule(const posting_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "editorial.schedule");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

const rules_state *posting_bench_rules(const posting_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "editorial.rules");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

const drafting_state *posting_bench_drafting(const posting_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "editorial.drafting");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

const posting_content_state *posting_bench_content(const posting_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "posting.content");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

const chan_sync_book *posting_bench_sync(const posting_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "channels.sync");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

const chan_watch_book *posting_bench_watch(const posting_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "channels.watch");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

const desk_jobs_state *posting_bench_desk(const posting_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "assist.desk_jobs");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

const posting_alerts_state *posting_bench_alerts(const posting_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "editorial.posting_alerts");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

const posting_facts_state *posting_bench_view_messages(const posting_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "editorial.posting_view_messages");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

const manual_state *posting_bench_manual(const posting_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "assist.manual");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

static uint8_t low_byte_of(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t byte;
    memcpy(&byte, &masked, sizeof byte);
    return byte;
}

static bool u16_of(size_t value, uint16_t *out) {
    if (value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool u32_of(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

void posting_bench_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t num) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[12] = low_byte_of(num >> 24);
    out[13] = low_byte_of(num >> 16);
    out[14] = low_byte_of(num >> 8);
    out[15] = low_byte_of(num);
}

static void fill_draft(editorial_draft_wanted *req, uint16_t text_len, const posting_bench_call *call) {
    memset(req, 0, sizeof *req);
    posting_bench_id(req->post_id, 0x10u, call->num);
    posting_bench_id(req->event_id, 0x20u, call->num);
    req->event_start_utc = POSTING_BENCH_START_UTC + 7200;
    req->revision = call->rev;
    req->editor = call->actor == EDITORIAL_ORIGIN_PERSON ? 42u : 0u;
    req->text_bytes = text_len;
    req->channel = 1u;
    req->brand = 1u;
    req->lang[0] = 'e';
    req->lang[1] = 'n';
    req->origin = call->actor;
    req->actor = call->actor;
}

static evstep_rc send_draft(posting_bench *bench, uint16_t kind, const posting_bench_call *call) {
    editorial_draft_wanted req;
    uint16_t text_len = 0;
    uint32_t total = 0;
    if (!u16_of(strlen(call->text), &text_len)) return EVSTEP_ARG;
    if (!u32_of(sizeof req + text_len, &total)) return EVSTEP_ARG;
    fill_draft(&req, text_len, call);
    memcpy(bench_payload, &req, sizeof req);
    if (text_len > 0) memcpy(bench_payload + sizeof req, call->text, text_len);
    return posting_bench_step(bench, kind, bench_payload, total);
}

evstep_rc posting_bench_draft(posting_bench *bench, const posting_bench_call *call) {
    return send_draft(bench, EDITORIAL_DRAFT_WANTED, call);
}

evstep_rc posting_bench_edit(posting_bench *bench, const posting_bench_call *call) {
    return send_draft(bench, EDITORIAL_EDIT_WANTED, call);
}

evstep_rc posting_bench_approve_ex(posting_bench *bench, const editorial_approve_wanted *req) {
    return posting_bench_step(bench, EDITORIAL_APPROVE_WANTED, req, sizeof *req);
}

evstep_rc posting_bench_approve(posting_bench *bench, const posting_bench_call *call) {
    editorial_approve_wanted req;
    memset(&req, 0, sizeof req);
    posting_bench_id(req.post_id, 0x10u, call->num);
    req.revision = call->rev;
    req.person = call->person;
    req.actor = call->actor;
    if (!posting_bench_approval_hash(bench, req.post_id, req.content_hash)) return EVSTEP_ARG;
    return posting_bench_approve_ex(bench, &req);
}

static evstep_rc send_note(posting_bench *bench, uint16_t kind, uint8_t reason, const posting_bench_call *call) {
    editorial_note_wanted req;
    uint16_t note_len = 0;
    uint32_t total = 0;
    if (!u16_of(strlen(call->text), &note_len)) return EVSTEP_ARG;
    if (!u32_of(sizeof req + note_len, &total)) return EVSTEP_ARG;
    memset(&req, 0, sizeof req);
    posting_bench_id(req.post_id, 0x10u, call->num);
    req.revision = call->rev;
    req.person = call->actor == EDITORIAL_ORIGIN_PERSON ? 42u : 0u;
    req.note_bytes = note_len;
    req.reason = reason;
    req.actor = call->actor;
    req.sender = call->actor;
    memcpy(bench_payload, &req, sizeof req);
    if (note_len > 0) memcpy(bench_payload + sizeof req, call->text, note_len);
    return posting_bench_step(bench, kind, bench_payload, total);
}

evstep_rc posting_bench_reject(posting_bench *bench, const posting_bench_call *call) {
    return send_note(bench, EDITORIAL_REJECT_WANTED, EDITORIAL_POST_REJECT_DECLINED, call);
}

evstep_rc posting_bench_withdraw(posting_bench *bench, const posting_bench_call *call) {
    return send_note(bench, EDITORIAL_WITHDRAW_WANTED, EDITORIAL_WITHDRAW_PERSON, call);
}

evstep_rc posting_bench_stale(posting_bench *bench, const posting_bench_call *call) {
    editorial_stale_wanted req;
    memset(&req, 0, sizeof req);
    posting_bench_id(req.post_id, 0x10u, call->num);
    req.cause_event_seq = bench->next_seq;
    req.revision = call->rev;
    req.reason = call->reason;
    req.actor = call->actor;
    return posting_bench_step(bench, EDITORIAL_STALE_WANTED, &req, sizeof req);
}

evstep_rc posting_bench_schedule_post(posting_bench *bench, const posting_bench_call *call) {
    editorial_schedule_wanted req;
    memset(&req, 0, sizeof req);
    posting_bench_id(req.post_id, 0x10u, call->num);
    req.due_utc = call->due_utc;
    req.revision = call->rev;
    req.channel = 1u;
    req.actor = call->actor;
    return posting_bench_step(bench, EDITORIAL_SCHEDULE_WANTED, &req, sizeof req);
}

evstep_rc posting_bench_tick(posting_bench *bench, uint32_t advance_s) {
    clock_tick tick;
    uint64_t advance_ms = (uint64_t)advance_s * 1000u;
    simclock_advance(&bench->clock, advance_ms);
    bench->tick_at_s += advance_s;
    memset(&tick, 0, sizeof tick);
    tick.at_s = bench->tick_at_s;
    return posting_bench_step(bench, EDITORIAL_CLOCK_TICK, &tick, sizeof tick);
}

evstep_rc posting_bench_pub_due(posting_bench *bench, const posting_bench_call *call) {
    editorial_pub_due_wanted req;
    memset(&req, 0, sizeof req);
    posting_bench_id(req.post_id, 0x10u, call->num);
    rigor_require(publications_key(req.post_id, call->rev, 1u, req.pub_id));
    req.due_utc = POSTING_BENCH_START_UTC + 100;
    req.revision = call->rev;
    req.channel = 1u;
    req.mode = call->mode;
    req.actor = call->actor;
    return posting_bench_step(bench, EDITORIAL_PUB_DUE_WANTED, &req, sizeof req);
}
