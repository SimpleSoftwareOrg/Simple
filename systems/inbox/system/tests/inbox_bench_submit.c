#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "lib/view/rows/rows.h"

static _Alignas(8) unsigned char inbox_bench_submit_buf[CALL_REQUEST_BYTES + 4096];

static void inbox_bench_front_noop(const ev_view *view, const ev_head *head,
                                   const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static void inbox_bench_init_people_routes(inbox_bench *bench) {
    bench->routes[5] = (ev_route){.from = INBOX_BENCH_INBOX, .from_kind = MAIL_DECLARE_ROW,
                                  .into = INBOX_BENCH_FRONT, .into_kind = MCP_DECLARE_ROW,
                                  .entry = &declare_row_entry};
    bench->routes[6] = (ev_route){.from = INBOX_BENCH_VENUE, .from_kind = PEOPLE_ADDED,
                                  .into = INBOX_BENCH_INBOX, .into_kind = INBOX_FOREIGN_PEOPLE_ADDED,
                                  .entry = &people_added_entry};
    bench->routes[7] = (ev_route){.from = INBOX_BENCH_VENUE, .from_kind = PEOPLE_NAMED,
                                  .into = INBOX_BENCH_INBOX, .into_kind = INBOX_FOREIGN_PEOPLE_NAMED,
                                  .entry = &people_named_entry};
    bench->routes[8] = (ev_route){.from = INBOX_BENCH_VENUE, .from_kind = PEOPLE_EMAIL_SET,
                                  .into = INBOX_BENCH_INBOX, .into_kind = INBOX_FOREIGN_PEOPLE_EMAIL_SET,
                                  .entry = &people_email_set_entry};
    bench->routes[9] = (ev_route){.from = INBOX_BENCH_VENUE, .from_kind = PEOPLE_REMOVED,
                                  .into = INBOX_BENCH_INBOX, .into_kind = INBOX_FOREIGN_PEOPLE_REMOVED,
                                  .entry = &people_removed_entry};
    bench->routes[10] = (ev_route){.from = INBOX_BENCH_VENUE, .from_kind = PEOPLE_OWNERS_SEEDED,
                                   .into = INBOX_BENCH_INBOX, .into_kind = INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED,
                                   .entry = &people_owners_seeded_entry};
}

static void inbox_bench_init_routes(inbox_bench *bench) {
    bench->routes[0] = (ev_route){.from = INBOX_BENCH_FRONT, .from_kind = MCP_CALL_REQUEST_8,
                                  .into = INBOX_BENCH_INBOX, .into_kind = INBOX_FOREIGN_CALL_REQUEST_8,
                                  .entry = &call_request_8_entry};
    bench->routes[1] = (ev_route){.from = INBOX_BENCH_FRONT, .from_kind = MCP_ENDPOINTS_VERDICT,
                                  .into = INBOX_BENCH_INBOX, .into_kind = INBOX_FOREIGN_ENDPOINTS_VERDICT,
                                  .entry = &endpoints_verdict_entry};
    bench->routes[2] = (ev_route){.from = INBOX_BENCH_INBOX, .from_kind = SOURCES_CALL_REPLY,
                                  .into = INBOX_BENCH_FRONT, .into_kind = MCP_CALL_REPLY,
                                  .entry = &call_reply_entry};
    bench->routes[3] = (ev_route){.from = INBOX_BENCH_INBOX, .from_kind = SOURCES_DECLARE_ROW,
                                  .into = INBOX_BENCH_FRONT, .into_kind = MCP_DECLARE_ROW,
                                  .entry = &declare_row_entry};
    bench->routes[4] = (ev_route){.from = INBOX_BENCH_INBOX, .from_kind = MAIL_CALL_REPLY,
                                  .into = INBOX_BENCH_FRONT, .into_kind = MCP_CALL_REPLY,
                                  .entry = &call_reply_entry};
    inbox_bench_init_people_routes(bench);
}

static void inbox_bench_init_venue_mod(inbox_bench *bench) {
    bench->venue_emits[0] = (ev_emit){.kind = PEOPLE_ADDED, .most = 1, .entry = &people_added_entry};
    bench->venue_emits[1] = (ev_emit){.kind = PEOPLE_NAMED, .most = 1, .entry = &people_named_entry};
    bench->venue_emits[2] = (ev_emit){.kind = PEOPLE_EMAIL_SET, .most = 1, .entry = &people_email_set_entry};
    bench->venue_emits[3] = (ev_emit){.kind = PEOPLE_REMOVED, .most = 1, .entry = &people_removed_entry};
    bench->venue_emits[4] = (ev_emit){.kind = PEOPLE_OWNERS_SEEDED, .most = 1,
                                      .entry = &people_owners_seeded_entry};
    bench->venue_handler = (ev_handler){.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
                                        .entry = &ev_rt_started_entry, .handle = inbox_bench_front_noop,
                                        .emits = bench->venue_emits, .emit_count = 5};
    bench->venue_mod = (ev_module){.name = "people.standin", .handlers = &bench->venue_handler,
                                   .handler_count = 1};
    bench->venue_inst = (ev_instance){.module = &bench->venue_mod};
    bench->venue_sub = (ev_subsystem){.name = "people", .catalog = &people_catalog,
                                      .instances = &bench->venue_inst, .instance_count = 1};
    bench->venue = (ev_system){.name = "venue", .subsystems = &bench->venue_sub, .subsystem_count = 1,
                               .step_bytes = INBOX_STEP_BYTES};
}

static void inbox_bench_init_front_mod(inbox_bench *bench) {
    bench->front_emits[0] = (ev_emit){.kind = MCP_CALL_REQUEST_8, .most = 1, .entry = &call_request_8_entry};
    bench->front_emits[1] = (ev_emit){.kind = MCP_ENDPOINTS_VERDICT, .most = 1, .entry = &endpoints_verdict_entry};
    bench->front_handlers[0] = (ev_handler){.kind = MCP_CALL_REPLY, .least = sizeof(call_reply),
                                            .entry = &call_reply_entry, .handle = inbox_bench_front_noop};
    bench->front_handlers[1] = (ev_handler){.kind = MCP_DECLARE_ROW, .least = sizeof(declare_row),
                                            .entry = &declare_row_entry, .handle = inbox_bench_front_noop};
    bench->front_handlers[2] = (ev_handler){.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
                                            .entry = &ev_rt_started_entry, .handle = inbox_bench_front_noop,
                                            .emits = bench->front_emits, .emit_count = 2};
    bench->front_mod = (ev_module){.name = "mcp.standin", .handlers = bench->front_handlers, .handler_count = 3};
}

void inbox_bench_wire_front(inbox_bench *bench) {
    inbox_bench_init_routes(bench);
    inbox_bench_init_front_mod(bench);
    inbox_bench_init_venue_mod(bench);
    bench->front_inst = (ev_instance){.module = &bench->front_mod};
    bench->front_sub = (ev_subsystem){.name = "mcp", .catalog = &mcp_catalog,
                                      .instances = &bench->front_inst, .instance_count = 1};
    bench->front = (ev_system){.name = "front", .subsystems = &bench->front_sub, .subsystem_count = 1,
                               .step_bytes = INBOX_STEP_BYTES};
    bench->systems[INBOX_BENCH_INBOX] = &inbox_system;
    bench->systems[INBOX_BENCH_FRONT] = &bench->front;
    bench->systems[INBOX_BENCH_VENUE] = &bench->venue;
    bench->application = (ev_application){.name = "inbox_bench", .systems = bench->systems,
                                          .system_count = INBOX_BENCH_SYSTEMS, .routes = bench->routes,
                                          .route_count = INBOX_BENCH_ROUTES};
}

bool inbox_bench_start(inbox_bench *bench) {
    ev_started started = {.starts = 1};
    return inbox_bench_step(bench, EV_KIND_STARTED, &started, sizeof started) == EVSTEP_DONE;
}

static bool inbox_bench_narrow_u8(size_t value, uint8_t *out) {
    if (value > UINT8_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool inbox_bench_narrow_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool inbox_bench_set_submit_settings(inbox_bench *bench, uint32_t worker_person, const char *site) {
    sources_submit_settings head = {.worker_count = 1, .site_count = 1};
    sources_submit_site row;
    size_t site_len = strlen(site);
    uint8_t site_u8 = 0;
    uint32_t total = 0;
    if (site_len == 0 || site_len > SOURCES_SUBMIT_SITE_NAME_MAX) return false;
    if (!inbox_bench_narrow_u8(site_len, &site_u8)) return false;
    if (!inbox_bench_narrow_u32(sizeof head + sizeof row, &total) || total > sizeof inbox_bench_submit_buf) {
        return false;
    }
    if (!submit_ask_worker_hash(worker_person, head.workers)) return false;
    memset(&row, 0, sizeof row);
    memcpy(row.name, site, site_len);
    row.name_bytes = site_u8;
    memcpy(inbox_bench_submit_buf, &head, sizeof head);
    memcpy(inbox_bench_submit_buf + sizeof head, &row, sizeof row);
    return inbox_bench_step(bench, SOURCES_SUBMIT_SETTINGS, inbox_bench_submit_buf, total) == EVSTEP_DONE;
}

bool inbox_bench_submit_call_spec(inbox_bench *bench, const inbox_bench_call_spec *spec) {
    size_t len = strlen(spec->args_json);
    uint32_t len_u32 = 0;
    uint32_t req_u32 = 0;
    call_request req;
    rawfile_origin origin = {.system = INBOX_BENCH_FRONT + 1U, .seq = bench->next_seq};
    inbox_bench_event wrapped;
    if (!inbox_bench_narrow_u32(len, &len_u32) || !inbox_bench_narrow_u32(sizeof req, &req_u32)) return false;
    if (req_u32 > sizeof inbox_bench_submit_buf - len_u32) return false;
    req = (call_request){.ticket = {.conn = bench->next_seq, .person = spec->person,
                                    .tool = spec->tool, .caller = CALL_CALLER_READER},
                         .starts = spec->starts,
                         .address = {.system = INBOX_BENCH_SYSTEM_NUM, .slot = SOURCES_SCOPE},
                         .args_bytes = len_u32};
    memcpy(inbox_bench_submit_buf, &req, sizeof req);
    if (len_u32 > 0) memcpy(inbox_bench_submit_buf + sizeof req, spec->args_json, len_u32);
    wrapped = (inbox_bench_event){.origin = &origin, .kind = INBOX_FOREIGN_CALL_REQUEST_8,
                                  .payload = inbox_bench_submit_buf, .len = req_u32 + len_u32};
    return inbox_bench_step_event(bench, &wrapped) == EVSTEP_DONE;
}

bool inbox_bench_submit_call(inbox_bench *bench, uint16_t tool, uint32_t person, const char *args_json) {
    inbox_bench_call_spec spec = {.starts = 1, .person = person, .tool = tool, .args_json = args_json};
    return inbox_bench_submit_call_spec(bench, &spec);
}

bool inbox_bench_send_verdict(inbox_bench *bench, const inbox_bench_verdict_spec *spec) {
    endpoints_verdict event;
    rawfile_origin origin = {.system = INBOX_BENCH_FRONT + 1U, .seq = bench->next_seq};
    inbox_bench_event wrapped;
    memset(&event, 0, sizeof event);
    event.address = (call_address){.system = INBOX_SYSTEM_NUMBER, .slot = INBOX_SOURCES_SLOT};
    event.row_kind = spec->row_kind;
    event.verdict = spec->verdict;
    event.row = spec->row;
    event.generation = 1;
    memcpy(event.hash, spec->hash, ENDPOINTS_HASH_BYTES);
    wrapped = (inbox_bench_event){.origin = &origin, .kind = INBOX_FOREIGN_ENDPOINTS_VERDICT,
                                  .payload = &event, .len = sizeof event};
    return inbox_bench_step_event(bench, &wrapped) == EVSTEP_DONE;
}

static bool inbox_bench_copy_answered(const rawfile_record *rec, sources_submit_answered *out_ans,
                                      char *out_text, size_t out_cap) {
    if (rec->head.kind != SOURCES_SUBMIT_ANSWERED || rec->head.len < sizeof *out_ans) return false;
    memcpy(out_ans, rec->payload, sizeof *out_ans);
    if (out_ans->text_bytes >= out_cap || rec->head.len != sizeof *out_ans + out_ans->text_bytes) {
        return false;
    }
    if (out_ans->text_bytes > 0) memcpy(out_text, rec->payload + sizeof *out_ans, out_ans->text_bytes);
    out_text[out_ans->text_bytes] = '\0';
    return true;
}

bool inbox_bench_last_submit_answered(const inbox_bench *bench, sources_submit_answered *out_ans,
                                      char *out_text, size_t out_cap) {
    uint32_t offset = 0;
    bool found = false;
    rawfile_record rec;
    while (offset < bench->area.used &&
           rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (inbox_bench_copy_answered(&rec, out_ans, out_text, out_cap)) found = true;
        offset += rec.size;
    }
    return found;
}

bool inbox_bench_last_submit_seen(const inbox_bench *bench, sources_submit_seen *out_seen) {
    uint32_t offset = 0;
    bool found = false;
    rawfile_record rec;
    while (offset < bench->area.used &&
           rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (rec.head.kind == SOURCES_SUBMIT_SEEN && rec.head.len == sizeof *out_seen) {
            memcpy(out_seen, rec.payload, sizeof *out_seen);
            found = true;
        }
        offset += rec.size;
    }
    return found;
}

static bool inbox_bench_bytes_match(const unsigned char *haystack, uint32_t hay_len,
                                    const char *needle, size_t need) {
    if (need == 0 || need > hay_len) return false;
    for (uint32_t off = 0; off + need <= hay_len; off++) {
        if (memcmp(haystack + off, needle, need) == 0) return true;
    }
    return false;
}

bool inbox_bench_emitted_lacks(const inbox_bench *bench, const char *forbidden) {
    uint32_t offset = 0;
    size_t need = strlen(forbidden);
    rawfile_record rec;
    while (offset < bench->area.used &&
           rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (rec.head.kind != INBOX_FOREIGN_CALL_REQUEST_8 && rec.head.kind != SOURCES_CALL_ASKED &&
            inbox_bench_bytes_match(rec.payload, rec.head.len, forbidden, need)) {
            return false;
        }
        offset += rec.size;
    }
    return true;
}

const submit_ask_book *inbox_bench_submit(const inbox_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "sources.submit_ask");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

bool inbox_bench_sources_call(inbox_bench *bench, const inbox_bench_mail_req *spec) {
    size_t len = strlen(spec->args_json);
    uint32_t len_u32 = 0;
    uint32_t req_u32 = 0;
    call_request req;
    rawfile_origin origin = {.system = INBOX_BENCH_FRONT + 1U, .seq = bench->next_seq};
    inbox_bench_event wrapped;
    if (!inbox_bench_narrow_u32(len, &len_u32) || !inbox_bench_narrow_u32(sizeof req, &req_u32)) return false;
    if (req_u32 > sizeof inbox_bench_submit_buf - len_u32) return false;
    req = (call_request){.ticket = {.conn = bench->next_seq, .person = spec->person,
                                    .tool = spec->tool, .caller = spec->caller},
                         .starts = 1U,
                         .address = {.system = INBOX_BENCH_SYSTEM_NUM, .slot = SOURCES_SCOPE},
                         .args_bytes = len_u32};
    memcpy(inbox_bench_submit_buf, &req, sizeof req);
    if (len_u32 > 0U) memcpy(inbox_bench_submit_buf + sizeof req, spec->args_json, len_u32);
    wrapped = (inbox_bench_event){.origin = &origin, .kind = INBOX_FOREIGN_CALL_REQUEST_8,
                                  .payload = inbox_bench_submit_buf, .len = req_u32 + len_u32};
    return inbox_bench_step_event(bench, &wrapped) == EVSTEP_DONE;
}

static bool inbox_bench_copy_src_reply(const rawfile_record *rec, call_reply *out_fixed, char *out_text,
                                       size_t out_cap) {
    core_buf_t render;
    if (rec->head.kind != SOURCES_CALL_REPLY || rec->head.len < sizeof *out_fixed) return false;
    memcpy(out_fixed, rec->payload, sizeof *out_fixed);
    if (rec->head.len != sizeof *out_fixed + out_fixed->bytes) return false;
    if (!core_buf_init(&render, out_text, out_cap)) return false;
    if (rows_render(rec->payload + sizeof *out_fixed, out_fixed->bytes, &render) != ROWS_RENDERED) return false;
    {
        size_t used = core_buf_len(&render);
        uint32_t used32 = 0;
        if (used > UINT32_MAX) return false;
        memcpy(&used32, &used, sizeof used32);
        out_fixed->bytes = used32;
    }
    return true;
}

bool inbox_bench_last_sources_reply(const inbox_bench *bench, call_reply *out_fixed, char *out_text,
                                    size_t out_cap) {
    uint32_t offset = 0;
    bool found = false;
    rawfile_record rec;
    while (offset < bench->area.used &&
           rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (inbox_bench_copy_src_reply(&rec, out_fixed, out_text, out_cap)) found = true;
        offset += rec.size;
    }
    return found;
}
