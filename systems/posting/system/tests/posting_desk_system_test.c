#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/view/declare/declare.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/assist/desk_ask/desk_ask.h"
#include "systems/posting/assist/desk_jobs/desk_jobs.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/tests/posting_args_kit.h"
#include "systems/posting/system/tests/posting_inbox_stub.h"
#include "systems/posting/system/tests/posting_rows_kit.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum { DESK_SYS_KINDS = 1024, DESK_SYS_REFS = 4096, DESK_SYS_INSTANCES = 128, DESK_SYS_AREA = 8388608,
       DESK_SYS_SCRATCH = 524288, DESK_SYS_RECS = 128, DESK_SYS_START_UTC = 1800000000, DESK_SYS_WORKER = 77 };
typedef struct desk_sys_rec { ev_head head; const unsigned char *payload; } desk_sys_rec;
typedef struct desk_sys_ask_spec {
    uint16_t slot; uint16_t tool; uint8_t caller; uint8_t reserved[3]; uint32_t person; uint32_t pad; const char *args;
} desk_sys_ask_spec;
typedef struct desk_sys_env {
    const ev_system *systems[4]; ev_application app; evplan plan;
    evplan_kind kinds[DESK_SYS_KINDS]; evplan_ref refs[DESK_SYS_REFS]; evplan_instance instances[DESK_SYS_INSTANCES];
    evstep_area area; uint64_t next_seq; uint64_t origin_seq; uint32_t tick_sec; uint32_t rec_count;
    desk_sys_rec recs[DESK_SYS_RECS]; char reply_text[2048]; uint8_t reply_err; uint8_t has_reply; uint8_t reserved[6];
} desk_sys_env;

static desk_sys_env desk_sys_state;
static _Alignas(16) unsigned char desk_sys_area[DESK_SYS_AREA];
static _Alignas(16) unsigned char desk_sys_scratch[DESK_SYS_SCRATCH];
static _Alignas(8) unsigned char desk_sys_buf[4096];
static char desk_sys_json[1536];

static const ev_entry *const desk_sys_front_entries[] = {
    &call_request_7_entry, &endpoints_verdict_entry, &call_reply_entry, &declare_row_entry};
static const ev_catalog *const desk_sys_front_libs[] = {&call_library, &endpoints_library, &declare_library};
static const ev_catalog desk_sys_front_catalog = {
    .name = "frontstub.mcp", .scope = 1, .entries = desk_sys_front_entries, .entry_count = 4,
    .libraries = desk_sys_front_libs, .library_count = 3};
static const ev_subsystem desk_sys_venue_sub[] = {
    {.name = "calendar", .catalog = &calendar_catalog}, {.name = "people", .catalog = &people_catalog}};
static const ev_kind_ref desk_sys_venue_inputs[] = {
    {CALENDAR_EVENT_SET, &calendar_event_set_entry}, {CALENDAR_EVENT_NAMED, &calendar_event_named_entry},
    {CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry}, {CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry},
    {CALENDAR_EVENT_CONTENT_SET, &calendar_event_content_set_entry}, {CALENDAR_EVENT_TICKETS_SET, &calendar_event_tickets_set_entry},
    {CALENDAR_EVENT_IMAGES_SET, &calendar_event_images_set_entry}, {PEOPLE_ADDED, &people_added_entry},
    {PEOPLE_EMAIL_SET, &people_email_set_entry}, {PEOPLE_REMOVED, &people_removed_entry},
    {PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry}};
static const ev_system desk_sys_venue = {
    .name = "venuestub", .subsystems = desk_sys_venue_sub, .subsystem_count = 2,
    .inputs = desk_sys_venue_inputs, .input_count = 11, .step_bytes = 65536, .inbox_bytes = 32768,
    .inbox_inputs = 8};

static void desk_sys_noop(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view; (void)head; (void)payload; (void)out;
}

static const ev_emit desk_sys_front_emits[] = {
    {.kind = 4096, .most = 1, .entry = &call_request_7_entry},
    {.kind = 4097, .most = 1, .entry = &endpoints_verdict_entry}};
static const ev_handler desk_sys_front_handlers[] = {
    {.kind = 4098, .least = sizeof(call_reply), .entry = &call_reply_entry, .handle = desk_sys_noop},
    {.kind = 4099, .least = sizeof(declare_row), .entry = &declare_row_entry, .handle = desk_sys_noop},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = desk_sys_noop, .emits = desk_sys_front_emits, .emit_count = 2}};
static const ev_module desk_sys_front_mod = {
    .name = "mcp.standin", .handlers = desk_sys_front_handlers, .handler_count = 3};
static const ev_instance desk_sys_front_inst[] = {{.module = &desk_sys_front_mod}};
static const ev_subsystem desk_sys_front_sub[] = {
    {.name = "mcp", .catalog = &desk_sys_front_catalog, .instances = desk_sys_front_inst, .instance_count = 1}};
static const ev_system desk_sys_front = {
    .name = "frontstub", .subsystems = desk_sys_front_sub, .subsystem_count = 1,
    .step_bytes = 262144, .inbox_bytes = 0, .inbox_inputs = 0};

static const ev_route desk_sys_routes[] = {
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
    {0, ASSIST_CALL_REPLY, 2, 4098, &call_reply_entry, false},
    {0, ASSIST_DECLARE_ROW, 2, 4099, &declare_row_entry, false},
    {0, CHANNELS_CALL_REPLY, 2, 4098, &call_reply_entry, false},
    {0, CHANNELS_DECLARE_ROW, 2, 4099, &declare_row_entry, false},
    {1, PEOPLE_ADDED, 0, POSTING_FOREIGN_PEOPLE_ADDED, &people_added_entry, false},
    {1, PEOPLE_EMAIL_SET, 0, POSTING_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry, false},
    {1, PEOPLE_REMOVED, 0, POSTING_FOREIGN_PEOPLE_REMOVED, &people_removed_entry, false},
    {1, PEOPLE_OWNERS_SEEDED, 0, POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry, false},
    {3, MAIL_WAITING_FOR_POSTING, 0, POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING, &mail_waiting_for_posting_entry, false},
};
static void desk_sys_id(uint8_t out[16], uint8_t tag, uint32_t num) {
    memset(out, 0, 16); out[0] = tag; out[15] = (uint8_t)(num & 0xFFu);
}

static uint32_t desk_sys_count_kind(uint16_t kind) {
    uint32_t total = 0;
    for (uint32_t idx = 0; idx < desk_sys_state.rec_count; idx++) {
        if (desk_sys_state.recs[idx].head.kind == kind) total += 1u;
    }
    return total;
}

static const desk_sys_rec *desk_sys_first_reply(void) {
    for (uint32_t idx = 0; idx < desk_sys_state.rec_count; idx++) {
        uint16_t kind = desk_sys_state.recs[idx].head.kind;
        if (kind == ASSIST_CALL_REPLY || kind == EDITORIAL_CALL_REPLY) return &desk_sys_state.recs[idx];
    }
    return NULL;
}

static void desk_sys_decode_reply(void) {
    const desk_sys_rec *rep = desk_sys_first_reply();
    call_reply reply;
    core_buf_t out_buf;
    if (rep == NULL || rep->head.len < CALL_REPLY_BYTES) return;
    memcpy(&reply, rep->payload, sizeof reply);
    desk_sys_state.has_reply = 1u;
    desk_sys_state.reply_err = reply.is_error;
    (void)core_buf_init(&out_buf, desk_sys_state.reply_text, sizeof desk_sys_state.reply_text - 1u);
    if (rows_render(rep->payload + CALL_REPLY_BYTES, rep->head.len - CALL_REPLY_BYTES, &out_buf) == ROWS_RENDERED) {
        desk_sys_state.reply_text[out_buf.len] = '\0';
    }
}

static void desk_sys_collect(uint32_t start, uint32_t total) {
    uint32_t offset = start; uint32_t end = start + total; rawfile_record rec;
    desk_sys_state.rec_count = 0; desk_sys_state.has_reply = 0; desk_sys_state.reply_err = 0; desk_sys_state.reply_text[0] = '\0';
    while (offset < end && rawfile_parse(desk_sys_state.area.bytes + offset, end - offset, offset, &rec)) {
        if (offset > start && desk_sys_state.rec_count < DESK_SYS_RECS) {
            desk_sys_state.recs[desk_sys_state.rec_count] = (desk_sys_rec){rec.head, rec.payload};
            desk_sys_state.rec_count += 1u;
        }
        offset += rec.size;
    }
    desk_sys_decode_reply();
}
static evstep_rc desk_sys_step(uint16_t kind, const void *payload, uint32_t len, uint16_t from_sys) {
    evstep_engine engine = {.plan = &desk_sys_state.plan, .scratch = desk_sys_scratch, .scratch_bytes = sizeof desk_sys_scratch};
    rawfile_origin origin = {.system = (uint16_t)(from_sys + 1u), .seq = desk_sys_state.origin_seq};
    evstep_input input = {.system = 0, .stored = false, .origin = from_sys > 0 ? &origin : NULL,
                          .head = {.len = len, .kind = kind, .seq = desk_sys_state.next_seq,
                                   .time_us = (int64_t)(DESK_SYS_START_UTC + desk_sys_state.tick_sec) * 1000000}, .payload = payload};
    evstep_result result; evstep_rc status = evstep_run(&engine, &input, &desk_sys_state.area, &result);
    if (status == EVSTEP_DONE || status == EVSTEP_REFUSED) {
        desk_sys_state.next_seq = result.next_seq; if (from_sys > 0) desk_sys_state.origin_seq += 1u;
        desk_sys_collect(result.start, result.bytes);
    }
    return status;
}
static bool desk_sys_open(void) {
    evwire_report report; evplan_args args; ev_started started = {.starts = 1};
    memset(&desk_sys_state, 0, sizeof desk_sys_state); memset(desk_sys_area, 0, sizeof desk_sys_area); memset(desk_sys_scratch, 0, sizeof desk_sys_scratch);
    desk_sys_state.systems[0] = &posting_system; desk_sys_state.systems[1] = &desk_sys_venue;
    desk_sys_state.systems[2] = &desk_sys_front; desk_sys_state.systems[3] = &posting_inbox_stub;
    desk_sys_state.app = (ev_application){.name = "posting_desk_test", .systems = desk_sys_state.systems,
                                          .system_count = 4, .routes = desk_sys_routes, .route_count = 20};
    args = (evplan_args){.application = &desk_sys_state.app, .mode = EVWIRE_STRICT,
                         .tables = {.kinds = desk_sys_state.kinds, .kind_cap = DESK_SYS_KINDS, .refs = desk_sys_state.refs,
                                    .ref_cap = DESK_SYS_REFS, .instances = desk_sys_state.instances, .instance_cap = DESK_SYS_INSTANCES}};
    desk_sys_state.area = (evstep_area){.bytes = desk_sys_area, .used = 0, .cap = sizeof desk_sys_area};
    desk_sys_state.next_seq = 1u; desk_sys_state.origin_seq = 1u;
    if (evplan_build(&desk_sys_state.plan, &args, &report) != EVPLAN_OK) return false;
    return desk_sys_step(EV_KIND_STARTED, &started, sizeof started, 0) == EVSTEP_DONE;
}

static void desk_sys_tick(ctest_t *test, uint16_t kind, uint32_t advance_sec) {
    clock_tick tick;
    desk_sys_state.tick_sec += advance_sec;
    tick = (clock_tick){.at_s = desk_sys_state.tick_sec, .missed = advance_sec > 0 ? advance_sec - 1u : 0};
    CHECK_EQ_I64(test, desk_sys_step(kind, &tick, sizeof tick, 0), EVSTEP_DONE);
}

static void desk_sys_drain_editorial(ctest_t *test, uint32_t count) {
    for (uint32_t idx = 0; idx < count; idx++) desk_sys_tick(test, EDITORIAL_CLOCK_TICK, 1u);
}

static const void *desk_sys_view(const char *name) {
    uint32_t bytes = 0;
    return evplan_state(&desk_sys_state.plan, 0, evplan_selector_named(&desk_sys_state.plan, 0, name), &bytes);
}

static const publications_book *desk_sys_pubs(void) {
    return desk_sys_view("editorial.publications");
}

static void desk_sys_setup_desk(ctest_t *test) {
    editorial_channel_desc desc = {
        .text_max_chars = 2200u, .caption_max_chars = 1024u, .image_max_bytes = 5242880u,
        .sched_min_s = 0u, .sched_max_s = 86400u, .media_formats = EDITORIAL_MEDIA_JPEG,
        .channel = 7u, .mode = 3u, .outcome_class = 4u, .enabled = 1u,
        .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS, .lang_count = 1u, .langs = {'e', 'n'}, .name_bytes = 4u};
    assist_playbook_set pb_ev = {.playbook_hash = {0x5Au}, .channel = 7u, .name_bytes = 8u};
    assist_desk_caller_set caller_ev = {.person = DESK_SYS_WORKER, .enabled = 1u};
    assist_desk_site_set site_ev = {.site_id = 3u, .channel = 7u, .flags = 1u};
    editorial_route_set rule = {.route_id = 7u, .channel = 7u, .kind_mask = 15u, .enabled = 1u, .lang = {'e', 'n'}};
    memcpy(desk_sys_buf, &desc, sizeof desc); memcpy(desk_sys_buf + sizeof desc, "desk", 4u);
    CHECK_EQ_I64(test, desk_sys_step(EDITORIAL_CHANNEL_DESC, desk_sys_buf, (uint32_t)sizeof desc + 4u, 0), EVSTEP_DONE);
    memcpy(desk_sys_buf, &pb_ev, sizeof pb_ev); memcpy(desk_sys_buf + sizeof pb_ev, "desk_pub", 8u);
    CHECK_EQ_I64(test, desk_sys_step(ASSIST_PLAYBOOK_SET, desk_sys_buf, (uint32_t)sizeof pb_ev + 8u, 0), EVSTEP_DONE);
    CHECK_EQ_I64(test, desk_sys_step(ASSIST_DESK_CALLER_SET, &caller_ev, sizeof caller_ev, 0), EVSTEP_DONE);
    CHECK_EQ_I64(test, desk_sys_step(ASSIST_DESK_SITE_SET, &site_ev, sizeof site_ev, 0), EVSTEP_DONE);
    CHECK_EQ_I64(test, desk_sys_step(EDITORIAL_ROUTE_SET, &rule, sizeof rule, 0), EVSTEP_DONE);
}

static void desk_sys_approve(ctest_t *test, const editorial_draft_wanted *draft) {
    calendar_event_set event = posting_content_kit_event_fact(draft->event_id, draft->event_start_utc);
    CHECK_EQ_I64(test, desk_sys_step(POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event, 1), EVSTEP_DONE);
    editorial_approve_wanted app = posting_content_kit_approve_wanted(desk_sys_view("posting.content"), draft->post_id);
    CHECK_EQ_I64(test, desk_sys_step(EDITORIAL_APPROVE_WANTED, &app, sizeof app, 0), EVSTEP_DONE);
}

static void desk_sys_draft_and_approve(ctest_t *test, uint32_t num, const char *text, uint8_t post_id[16]) {
    uint16_t text_len = (uint16_t)strlen(text);
    editorial_draft_wanted draft = {.event_start_utc = DESK_SYS_START_UTC + 7200, .revision = 1u,
                                    .text_bytes = text_len, .channel = 7u, .brand = 1u,
                                    .lang = {'e', 'n'}, .origin = 1u, .actor = 1u};
    desk_sys_id(post_id, 0x10u, num);
    memcpy(draft.post_id, post_id, 16);
    desk_sys_id(draft.event_id, 0x20u, num);
    memcpy(desk_sys_buf, &draft, sizeof draft);
    memcpy(desk_sys_buf + sizeof draft, text, text_len);
    CHECK_EQ_I64(test, desk_sys_step(EDITORIAL_DRAFT_WANTED, desk_sys_buf, (uint32_t)sizeof draft + text_len, 0),
                 EVSTEP_DONE);
    desk_sys_approve(test, &draft);
}

typedef struct desk_sys_job_ids {
    uint8_t job_id[16];
    uint8_t pub_id[16];
} desk_sys_job_ids;

static void desk_sys_due_job(ctest_t *test, uint32_t num, const char *text, desk_sys_job_ids *ids) {
    uint8_t post_id[16];
    editorial_schedule_wanted sched = {.due_utc = DESK_SYS_START_UTC + 50, .revision = 1u, .channel = 7u, .actor = 1u};
    desk_sys_draft_and_approve(test, num, text, post_id);
    memcpy(sched.post_id, post_id, 16);
    CHECK_EQ_I64(test, desk_sys_step(EDITORIAL_SCHEDULE_WANTED, &sched, sizeof sched, 0), EVSTEP_DONE);
    desk_sys_tick(test, EDITORIAL_CLOCK_TICK, 100u);
    desk_sys_tick(test, ASSIST_CLOCK_TICK, 1u);
    CHECK(test, desk_jobs_pub_key(post_id, 1u, 7u, ids->pub_id));
    CHECK(test, desk_jobs_job_key(ids->pub_id, ids->job_id));
}

static void desk_sys_ask(ctest_t *test, const desk_sys_ask_spec *spec) {
    uint32_t args_len = (uint32_t)strlen(spec->args);
    call_request req = {.ticket = {.conn = desk_sys_state.next_seq, .person = spec->person,
                                   .tool = spec->tool, .caller = spec->caller},
                        .starts = 1u, .address = {.system = 1u, .slot = spec->slot}, .args_bytes = args_len};
    memcpy(desk_sys_buf, &req, sizeof req);
    memcpy(desk_sys_buf + sizeof req, spec->args, args_len);
    CHECK_EQ_I64(test, desk_sys_step(POSTING_FOREIGN_CALL_REQUEST_7, desk_sys_buf,
                                     (uint32_t)sizeof req + args_len, 2), EVSTEP_DONE);
    CHECK_EQ_U64(test, desk_sys_state.has_reply, 1);
    CHECK(test, desk_sys_state.reply_err != 0u || posting_args_kit_served(spec->slot, spec->tool, spec->args));
}

static void desk_sys_ask_desk(ctest_t *test, uint16_t tool, const char *args) {
    desk_sys_ask_spec spec = {.slot = ASSIST_SCOPE, .tool = tool, .caller = 2u,
                              .person = DESK_SYS_WORKER, .args = args};
    desk_sys_ask(test, &spec);
}

static void t_desk_sys_tables_and_empty_claim(ctest_t *test) {
    CHECK_EQ_I64(test, posting_rows_kit_check(), DECLARE_FINE);
    CHECK(test, desk_sys_open());
    desk_sys_setup_desk(test);
    desk_sys_ask_desk(test, 0u, "{}");
    CHECK_EQ_U64(test, desk_sys_state.reply_err, 0);
    CHECK_EQ_STR(test, desk_sys_state.reply_text, "{\"status\":\"none\"}");
}

static void desk_sys_verify_claim_and_renew(ctest_t *test, const char *job_hex) {
    desk_sys_ask_desk(test, 0u, "{}");
    CHECK(test, strstr(desk_sys_state.reply_text, "\"text_bytes\":83") != NULL);
    CHECK(test, strstr(desk_sys_state.reply_text, "Desk live copy") == NULL);
    CHECK(test, strstr(desk_sys_state.reply_text, "\"images\":[]") != NULL);
    desk_sys_drain_editorial(test, 2u);
    (void)snprintf(desk_sys_json, sizeof desk_sys_json, "{\"job_id\":\"%s\",\"lease_seq\":1}", job_hex);
    desk_sys_ask_desk(test, 2u, desk_sys_json);
    CHECK(test, strstr(desk_sys_state.reply_text, "{\"status\":\"ok\",\"lease_end_utc\":") != NULL);
}

static void desk_sys_report_live(ctest_t *test, const char *hashes, uint8_t confirmed) {
    desk_sys_job_ids ids;
    char job_hex[33], pub_hex[33];
    static const char url[] = "https://desk.example.test/posts/1";
    const publications_record *rec;
    CHECK(test, desk_sys_open());
    desk_sys_setup_desk(test);
    desk_sys_due_job(test, 1u, "Desk live copy", &ids);
    posting_args_kit_hex(ids.job_id, 16, job_hex);
    posting_args_kit_hex(ids.pub_id, 16, pub_hex);
    desk_sys_verify_claim_and_renew(test, job_hex);
    (void)snprintf(desk_sys_json, sizeof desk_sys_json,
                   "{\"job_id\":\"%s\",\"pub_id\":\"%s\",\"lease_seq\":1,\"result\":\"live\","
                   "\"stop_reason\":0,\"submitted\":true,\"url\":\"%s\",\"evidence_hashes\":[%s]}",
                   job_hex, pub_hex, url, hashes);
    desk_sys_ask_desk(test, 1u, desk_sys_json);
    CHECK_EQ_STR(test, desk_sys_state.reply_text, "{\"status\":\"ok\"}");
    desk_sys_ask_desk(test, 1u, desk_sys_json);
    CHECK_EQ_STR(test, desk_sys_state.reply_text, "{\"status\":\"ok\"}");
    CHECK_EQ_U64(test, desk_sys_count_kind(ASSIST_JOB_REPORTED), 0);
    desk_sys_drain_editorial(test, 2u);
    rec = publications_by_id(desk_sys_pubs(), ids.pub_id);
    CHECK(test, rec != NULL && rec->state == 3u && rec->confirmed == confirmed);
    CHECK(test, core_str_eq(publications_url(desk_sys_pubs(), rec), core_str_from_cstr(url)));
}

static void t_desk_sys_claim_renew_live_and_repeat(ctest_t *test) {
    desk_sys_report_live(test, "", 0);
    desk_sys_report_live(test, "\"00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\"", 1u);
}

static void desk_sys_check_waiting_and_quiet(ctest_t *test, const char *pub_hex, const uint8_t pub_id[16],
                                              uint32_t ignored_before) {
    editorial_posting_editor_set reader_ev = {.person = 55u, .role = 1u};
    const publications_record *rec;
    CHECK_EQ_I64(test, desk_sys_step(EDITORIAL_POSTING_EDITOR_SET, &reader_ev, sizeof reader_ev, 0), EVSTEP_DONE);
    desk_sys_ask(test, &(desk_sys_ask_spec){.slot = EDITORIAL_SCOPE, .tool = 0u, .caller = 1u, .person = 55u, .args = "{}"});
    CHECK_EQ_U64(test, desk_sys_state.reply_err, 0u);
    CHECK(test, strstr(desk_sys_state.reply_text, pub_hex) != NULL);
    CHECK(test, strstr(desk_sys_state.reply_text, "state=waits_person") != NULL);
    CHECK(test, strstr(desk_sys_state.reply_text, "action=complete_challenge") != NULL);
    for (uint32_t idx = 0; idx < 100u; idx++) {
        desk_sys_tick(test, EDITORIAL_CLOCK_TICK, 1u);
        for (uint16_t kind = EDITORIAL_PUB_DUE; kind <= EDITORIAL_PUB_WAITS_PERSON; kind++) {
            CHECK_EQ_U64(test, desk_sys_count_kind(kind), 0u);
        }
        CHECK_EQ_U64(test, desk_sys_count_kind(EDITORIAL_REJECTED), 0u);
    }
    CHECK_EQ_U64(test, desk_sys_pubs()->pending_count, 0u);
    rec = publications_by_id(desk_sys_pubs(), pub_id);
    CHECK(test, rec != NULL && rec->state == 6u && rec->reason == 3u);
    CHECK_EQ_U64(test, desk_sys_pubs()->n_ignored, ignored_before);
}

static void t_desk_sys_stopped_waits_person(ctest_t *test) {
    desk_sys_job_ids ids;
    char job_hex[33], pub_hex[33];
    uint32_t ignored_before;
    const publications_record *rec;
    CHECK(test, desk_sys_open());
    desk_sys_setup_desk(test);
    desk_sys_due_job(test, 2u, "Desk stop copy", &ids);
    posting_args_kit_hex(ids.job_id, 16, job_hex);
    posting_args_kit_hex(ids.pub_id, 16, pub_hex);
    desk_sys_ask_desk(test, 0u, "{}");
    desk_sys_drain_editorial(test, 2u);
    ignored_before = desk_sys_pubs()->n_ignored;
    (void)snprintf(desk_sys_json, sizeof desk_sys_json,
                   "{\"job_id\":\"%s\",\"pub_id\":\"%s\",\"lease_seq\":1,\"result\":\"stopped\","
                   "\"stop_reason\":5,\"submitted\":true,\"evidence_hashes\":[]}", job_hex, pub_hex);
    desk_sys_ask_desk(test, 1u, desk_sys_json);
    desk_sys_tick(test, EDITORIAL_CLOCK_TICK, 1u);
    CHECK_EQ_U64(test, desk_sys_count_kind(EDITORIAL_PUB_WAITS_PERSON), 1u);
    rec = publications_by_id(desk_sys_pubs(), ids.pub_id);
    CHECK(test, rec != NULL && rec->state == 6u && rec->reason == 3u);
    desk_sys_check_waiting_and_quiet(test, pub_hex, ids.pub_id, ignored_before);
}

static void t_desk_sys_lease_expiry_marks_unknown(ctest_t *test) {
    desk_sys_job_ids ids;
    char job_hex[33], pub_hex[33];
    const publications_record *rec;
    CHECK(test, desk_sys_open());
    desk_sys_setup_desk(test);
    desk_sys_due_job(test, 3u, "Desk expire copy", &ids);
    posting_args_kit_hex(ids.job_id, 16, job_hex);
    posting_args_kit_hex(ids.pub_id, 16, pub_hex);
    desk_sys_ask_desk(test, 0u, "{}");
    desk_sys_drain_editorial(test, 2u);
    desk_sys_tick(test, ASSIST_CLOCK_TICK, 901u);
    desk_sys_drain_editorial(test, 2u);
    rec = publications_by_id(desk_sys_pubs(), ids.pub_id);
    CHECK(test, rec != NULL && rec->state == 5u && rec->reason == 5u);
    (void)snprintf(desk_sys_json, sizeof desk_sys_json,
                   "{\"job_id\":\"%s\",\"pub_id\":\"%s\",\"lease_seq\":1,\"result\":\"failed\","
                   "\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}", job_hex, pub_hex);
    desk_sys_ask_desk(test, 1u, desk_sys_json);
    CHECK_EQ_STR(test, desk_sys_state.reply_text, "lease_lost");
    desk_sys_ask_desk(test, 0u, "{}");
    CHECK_EQ_STR(test, desk_sys_state.reply_text, "{\"status\":\"none\"}");
}
static void t_desk_sys_caller_isolation_both_directions(ctest_t *test) {
    editorial_posting_editor_set ed_ev = {.person = DESK_SYS_WORKER, .role = 2u};
    editorial_posting_approver_set ap_ev = {.person = DESK_SYS_WORKER, .enabled = 1u};
    CHECK(test, desk_sys_open()); desk_sys_setup_desk(test);
    CHECK_EQ_I64(test, desk_sys_step(EDITORIAL_POSTING_EDITOR_SET, &ed_ev, sizeof ed_ev, 0), EVSTEP_DONE);
    CHECK_EQ_I64(test, desk_sys_step(EDITORIAL_POSTING_APPROVER_SET, &ap_ev, sizeof ap_ev, 0), EVSTEP_DONE);
    for (uint16_t tool = 0u; tool < POSTING_TOOLS; tool++) {
        desk_sys_ask(test, &(desk_sys_ask_spec){.slot = EDITORIAL_SCOPE, .tool = tool, .caller = 2u, .person = DESK_SYS_WORKER, .args = "{}"});
        CHECK_EQ_U64(test, desk_sys_state.reply_err, 1);
        CHECK(test, strstr(desk_sys_state.reply_text, "only an active person") != NULL);
    }
    for (uint16_t tool = 0u; tool < ASSIST_DESK_TOOLS; tool++) {
        desk_sys_ask(test, &(desk_sys_ask_spec){.slot = ASSIST_SCOPE, .tool = tool, .caller = 1u, .person = DESK_SYS_WORKER, .args = "{}"});
        CHECK_EQ_STR(test, desk_sys_state.reply_text, "not_allowed");
        desk_sys_ask(test, &(desk_sys_ask_spec){.slot = ASSIST_SCOPE, .tool = tool, .caller = 3u, .person = DESK_SYS_WORKER, .args = "{}"});
        CHECK_EQ_STR(test, desk_sys_state.reply_text, "not_allowed");
        desk_sys_ask(test, &(desk_sys_ask_spec){.slot = ASSIST_SCOPE, .tool = tool, .caller = 2u, .person = 99u, .args = "{}"});
        CHECK_EQ_STR(test, desk_sys_state.reply_text, "not_allowed");
    }
}
static void t_desk_sys_untypeable_and_too_long_refused(ctest_t *test) {
    desk_sys_job_ids ids; CHECK(test, desk_sys_open()); desk_sys_setup_desk(test);
    desk_sys_due_job(test, 8u, "HiddenWord \xE2\x80\xAE\xE2\x81\xA6", &ids); desk_sys_ask_desk(test, 0u, "{}");
    CHECK_EQ_U64(test, desk_sys_state.reply_err, 1u);
    CHECK_EQ_STR(test, desk_sys_state.reply_text, "bad_content: text not typeable (2 characters)");
    CHECK(test, strstr(desk_sys_state.reply_text, "HiddenWord") == NULL);
    CHECK_EQ_U64(test, desk_sys_count_kind(ASSIST_JOB_CLAIMED), 0u);
}
static void t_desk_sys_stale_after_approval_refused(ctest_t *test) {
    desk_sys_job_ids ids; editorial_stale_wanted stale = {0}; uint8_t post_id[16];
    CHECK(test, desk_sys_open()); desk_sys_setup_desk(test);
    desk_sys_due_job(test, 9u, "Stale desk copy", &ids); desk_sys_id(post_id, 0x10u, 9u);
    memcpy(stale.post_id, post_id, 16u); stale.revision = 1u; stale.reason = 1u; stale.actor = 1u;
    CHECK_EQ_I64(test, desk_sys_step(EDITORIAL_STALE_WANTED, &stale, sizeof stale, 0), EVSTEP_DONE);
    desk_sys_ask_desk(test, 0u, "{}");
    CHECK_EQ_U64(test, desk_sys_state.reply_err, 1u);
    CHECK_EQ_STR(test, desk_sys_state.reply_text, "bad_content");
    CHECK_EQ_U64(test, desk_sys_count_kind(ASSIST_JOB_CLAIMED), 0u);
}
static void desk_sys_due_job_with_image(ctest_t *test, uint32_t num, const char *text, desk_sys_job_ids *ids) {
    uint8_t post_id[16]; uint16_t text_len = (uint16_t)strlen(text);
    editorial_draft_wanted draft = {.event_start_utc = DESK_SYS_START_UTC + 7200, .revision = 1u, .text_bytes = text_len,
                                    .channel = 7u, .brand = 1u, .image_count = 1u, .lang = {'e', 'n'}, .origin = 1u, .actor = 1u};
    editorial_schedule_wanted sched = {.due_utc = DESK_SYS_START_UTC + 50, .revision = 1u, .channel = 7u, .actor = 1u};
    desk_sys_id(post_id, 0x10u, num); memcpy(draft.post_id, post_id, 16u); desk_sys_id(draft.event_id, 0x20u, num);
    memcpy(draft.images, "hero-1", 6u); memcpy(desk_sys_buf, &draft, sizeof draft); memcpy(desk_sys_buf + sizeof draft, text, text_len);
    CHECK_EQ_I64(test, desk_sys_step(EDITORIAL_DRAFT_WANTED, desk_sys_buf, (uint32_t)sizeof draft + text_len, 0), EVSTEP_DONE);
    desk_sys_approve(test, &draft);
    memcpy(sched.post_id, post_id, 16u); CHECK_EQ_I64(test, desk_sys_step(EDITORIAL_SCHEDULE_WANTED, &sched, sizeof sched, 0), EVSTEP_DONE);
    desk_sys_tick(test, EDITORIAL_CLOCK_TICK, 100u); desk_sys_tick(test, ASSIST_CLOCK_TICK, 1u);
    CHECK(test, desk_jobs_pub_key(post_id, 1u, 7u, ids->pub_id) && desk_jobs_job_key(ids->pub_id, ids->job_id));
}
static void desk_sys_check_wait_reason(ctest_t *test, const uint8_t pub_id[16], const char *want_note) {
    const publications_record *rec = publications_by_id(desk_sys_pubs(), pub_id);
    CHECK(test, rec != NULL && rec->state == 6u && rec->reason == 5u);
    CHECK(test, core_str_eq(publications_text(desk_sys_pubs(), rec), core_str_from_cstr(want_note)));
}
static void desk_sys_check_desk_wait_quiet(ctest_t *test, const char *pub_hex, const char *secret) {
    editorial_posting_editor_set reader_ev = {.person = 55u, .role = 1u};
    CHECK_EQ_I64(test, desk_sys_step(EDITORIAL_POSTING_EDITOR_SET, &reader_ev, sizeof reader_ev, 0), EVSTEP_DONE);
    desk_sys_ask(test, &(desk_sys_ask_spec){.slot = EDITORIAL_SCOPE, .tool = 0u, .caller = 1u, .person = 55u, .args = "{}"});
    CHECK_EQ_U64(test, desk_sys_state.reply_err, 0u);
    CHECK(test, strstr(desk_sys_state.reply_text, pub_hex) != NULL && strstr(desk_sys_state.reply_text, "action=fix_desk_content") != NULL);
    CHECK(test, strstr(desk_sys_state.reply_text, "reason=desk_content") != NULL && strstr(desk_sys_state.reply_text, secret) == NULL);
    for (uint32_t idx = 0u; idx < 20u; idx++) {
        desk_sys_tick(test, EDITORIAL_CLOCK_TICK, 1u); CHECK_EQ_U64(test, desk_sys_count_kind(EDITORIAL_PUB_WAITS_PERSON), 0u);
    }
}
static void t_desk_sys_old_approval_waits_once_and_not_claimed(ctest_t *test) {
    static desk_sys_job_ids bad_ids; static desk_sys_job_ids img_ids; static desk_sys_job_ids ok_ids; static char bad_hex[33];
    CHECK(test, desk_sys_open()); desk_sys_setup_desk(test);
    desk_sys_due_job(test, 10u, "SecretWord \xE2\x80\xAE", &bad_ids); desk_sys_tick(test, EDITORIAL_CLOCK_TICK, 1u);
    CHECK_EQ_U64(test, desk_sys_count_kind(EDITORIAL_PUB_WAITS_PERSON), 1u);
    desk_sys_check_wait_reason(test, bad_ids.pub_id, "desk cannot type post (1 character, first field body_text)");
    posting_args_kit_hex(bad_ids.pub_id, 16u, bad_hex); desk_sys_check_desk_wait_quiet(test, bad_hex, "SecretWord");
    desk_sys_ask_desk(test, 0u, "{}"); CHECK_EQ_STR(test, desk_sys_state.reply_text, "{\"status\":\"none\"}");
    desk_sys_due_job_with_image(test, 11u, "Image desk post", &img_ids); desk_sys_tick(test, EDITORIAL_CLOCK_TICK, 1u);
    desk_sys_check_wait_reason(test, img_ids.pub_id, "desk cannot take images (1 image)");
    desk_sys_due_job(test, 12u, "Clean next desk post", &ok_ids); desk_sys_ask_desk(test, 0u, "{}");
    CHECK_EQ_U64(test, desk_sys_state.reply_err, 0u); CHECK(test, strstr(desk_sys_state.reply_text, "\"status\":\"job\"") != NULL);
}

CTEST_SUITE("posting_desk_system",
            {"tables_and_empty_claim", t_desk_sys_tables_and_empty_claim},
            {"claim_renew_live_and_repeat", t_desk_sys_claim_renew_live_and_repeat},
            {"stopped_waits_person", t_desk_sys_stopped_waits_person},
            {"lease_expiry_marks_unknown", t_desk_sys_lease_expiry_marks_unknown},
            {"caller_isolation_both_directions", t_desk_sys_caller_isolation_both_directions},
            {"untypeable_and_too_long_refused", t_desk_sys_untypeable_and_too_long_refused},
            {"stale_after_approval_refused", t_desk_sys_stale_after_approval_refused},
            {"old_approval_waits_once_and_not_claimed", t_desk_sys_old_approval_waits_once_and_not_claimed})
