#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/view/declare/declare.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/assist/desk_ask/desk_ask.h"
#include "systems/posting/assist/desk_setup/desk_setup.h"
#include "systems/posting/channels/chan_setup/chan_setup.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/tests/posting_inbox_stub.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
enum {
    SETUP_SYS_KINDS = 1024, SETUP_SYS_REFS = 4096, SETUP_SYS_INSTANCES = 128,
    SETUP_SYS_AREA = 8388608, SETUP_SYS_SCRATCH = 524288, SETUP_SYS_RECS = 256,
    SETUP_SYS_START_UTC = 1800000000
};

typedef struct setup_sys_rec { ev_head head; const unsigned char *payload; } setup_sys_rec;
typedef struct setup_sys_call {
    uint16_t slot, tool;
    uint8_t caller, reserved[3];
    uint32_t person, pad;
    const char *args;
} setup_sys_call;

typedef struct setup_sys_env {
    const ev_system *systems[4];
    ev_application app;
    evplan plan;
    evplan_kind kinds[SETUP_SYS_KINDS];
    evplan_ref refs[SETUP_SYS_REFS];
    evplan_instance instances[SETUP_SYS_INSTANCES];
    evstep_area area;
    uint64_t next_seq, origin_seq;
    uint32_t tick_sec, rec_count;
    setup_sys_rec recs[SETUP_SYS_RECS];
    char reply_text[2048];
    uint8_t reply_err, has_reply, reserved[6];
} setup_sys_env;

static setup_sys_env sys_env;
static _Alignas(16) unsigned char sys_area[SETUP_SYS_AREA];
static _Alignas(16) unsigned char sys_scratch[SETUP_SYS_SCRATCH];
static _Alignas(8) unsigned char sys_buf[8192];
static char sys_json[512];

static const ev_entry *const setup_sys_front_entries[] = {
    &call_request_7_entry, &endpoints_verdict_entry, &call_reply_entry, &declare_row_entry};
static const ev_catalog *const setup_sys_front_libs[] = {&call_library, &endpoints_library, &declare_library};
static const ev_catalog setup_sys_front_cat = {
    .name = "frontstub.mcp", .scope = 1, .entries = setup_sys_front_entries, .entry_count = 4,
    .libraries = setup_sys_front_libs, .library_count = 3};
static const ev_subsystem setup_sys_venue_sub[] = {
    {.name = "calendar", .catalog = &calendar_catalog}, {.name = "people", .catalog = &people_catalog}};
static const ev_kind_ref setup_sys_venue_inputs[] = {
    {CALENDAR_EVENT_SET, &calendar_event_set_entry}, {CALENDAR_EVENT_NAMED, &calendar_event_named_entry},
    {CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry}, {CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry},
    {CALENDAR_EVENT_CONTENT_SET, &calendar_event_content_set_entry}, {CALENDAR_EVENT_TICKETS_SET, &calendar_event_tickets_set_entry},
    {CALENDAR_EVENT_IMAGES_SET, &calendar_event_images_set_entry}, {PEOPLE_ADDED, &people_added_entry},
    {PEOPLE_EMAIL_SET, &people_email_set_entry}, {PEOPLE_REMOVED, &people_removed_entry},
    {PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry}};
static const ev_system setup_sys_venue = {
    .name = "venuestub", .subsystems = setup_sys_venue_sub, .subsystem_count = 2,
    .inputs = setup_sys_venue_inputs, .input_count = 11, .step_bytes = 65536,
    .inbox_bytes = 32768, .inbox_inputs = 8};

static void posting_setup_sys_noop(const ev_view *view, const ev_head *head,
                                   const unsigned char *payload, ev_out *out) {
    (void)view; (void)head; (void)payload; (void)out;
}

static const ev_emit setup_sys_front_emits[] = {
    {.kind = 4096, .most = 1, .entry = &call_request_7_entry},
    {.kind = 4097, .most = 1, .entry = &endpoints_verdict_entry}};
static const ev_handler setup_sys_front_handlers[] = {
    {.kind = 4098, .least = sizeof(call_reply), .entry = &call_reply_entry, .handle = posting_setup_sys_noop},
    {.kind = 4099, .least = sizeof(declare_row), .entry = &declare_row_entry, .handle = posting_setup_sys_noop},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = posting_setup_sys_noop, .emits = setup_sys_front_emits, .emit_count = 2}};
static const ev_module setup_sys_front_mod = {
    .name = "mcp.standin", .handlers = setup_sys_front_handlers, .handler_count = 3};
static const ev_instance setup_sys_front_inst[] = {{.module = &setup_sys_front_mod}};
static const ev_subsystem setup_sys_front_sub[] = {
    {.name = "mcp", .catalog = &setup_sys_front_cat, .instances = setup_sys_front_inst, .instance_count = 1}};
static const ev_system setup_sys_front = {
    .name = "frontstub", .subsystems = setup_sys_front_sub, .subsystem_count = 1,
    .step_bytes = 262144, .inbox_bytes = 0, .inbox_inputs = 0};

static const ev_route setup_sys_routes[] = {
    {1, CALENDAR_EVENT_SET, 0, POSTING_FOREIGN_CALENDAR_EVENT_SET, &calendar_event_set_entry, false},
    {1, CALENDAR_EVENT_NAMED, 0, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, &calendar_event_named_entry, false},
    {1, CALENDAR_EVENT_SLUGGED, 0, POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry, false},
    {1, CALENDAR_EVENT_REMOVED, 0, POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry, false},
    {1, CALENDAR_EVENT_CONTENT_SET, 0, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, &calendar_event_content_set_entry, false},
    {1, CALENDAR_EVENT_TICKETS_SET, 0, POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET, &calendar_event_tickets_set_entry, false},
    {1, CALENDAR_EVENT_IMAGES_SET, 0, POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, &calendar_event_images_set_entry, false},
    {1, PEOPLE_ADDED, 0, POSTING_FOREIGN_PEOPLE_ADDED, &people_added_entry, false},
    {1, PEOPLE_EMAIL_SET, 0, POSTING_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry, false},
    {1, PEOPLE_REMOVED, 0, POSTING_FOREIGN_PEOPLE_REMOVED, &people_removed_entry, false},
    {1, PEOPLE_OWNERS_SEEDED, 0, POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry, false},
    {2, 4096, 0, POSTING_FOREIGN_CALL_REQUEST_7, &call_request_7_entry, false},
    {2, 4097, 0, POSTING_FOREIGN_ENDPOINTS_VERDICT, &endpoints_verdict_entry, false},
    {0, EDITORIAL_CALL_REPLY, 2, 4098, &call_reply_entry, false}, {0, EDITORIAL_DECLARE_ROW, 2, 4099, &declare_row_entry, false},
    {0, ASSIST_CALL_REPLY, 2, 4098, &call_reply_entry, false}, {0, ASSIST_DECLARE_ROW, 2, 4099, &declare_row_entry, false},
    {0, CHANNELS_CALL_REPLY, 2, 4098, &call_reply_entry, false}, {0, CHANNELS_DECLARE_ROW, 2, 4099, &declare_row_entry, false},
    {3, MAIL_WAITING_FOR_POSTING, 0, POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING, &mail_waiting_for_posting_entry, false},
};

static uint32_t posting_setup_sys_count(uint16_t kind) {
    uint32_t total = 0u;
    for (uint32_t idx = 0u; idx < sys_env.rec_count; idx++) {
        if (sys_env.recs[idx].head.kind == kind) total += 1u;
    }
    return total;
}

static void posting_setup_sys_decode_reply(void) {
    for (uint32_t idx = 0u; idx < sys_env.rec_count; idx++) {
        uint16_t kind = sys_env.recs[idx].head.kind;
        call_reply reply;
        core_buf_t out_buf;
        if (kind != EDITORIAL_CALL_REPLY && kind != CHANNELS_CALL_REPLY && kind != ASSIST_CALL_REPLY) continue;
        if (sys_env.recs[idx].head.len < CALL_REPLY_BYTES) return;
        memcpy(&reply, sys_env.recs[idx].payload, sizeof reply);
        sys_env.has_reply = 1u;
        sys_env.reply_err = reply.is_error;
        (void)core_buf_init(&out_buf, sys_env.reply_text, sizeof sys_env.reply_text - 1u);
        if (rows_render(sys_env.recs[idx].payload + CALL_REPLY_BYTES,
                        sys_env.recs[idx].head.len - CALL_REPLY_BYTES, &out_buf) == ROWS_RENDERED) {
            sys_env.reply_text[out_buf.len] = '\0';
        }
        return;
    }
}

static void posting_setup_sys_collect(uint32_t start, uint32_t total) {
    uint32_t offset = start, end = start + total;
    rawfile_record rec;
    sys_env.rec_count = 0u;
    sys_env.has_reply = 0u;
    sys_env.reply_err = 0u;
    sys_env.reply_text[0] = '\0';
    while (offset < end && rawfile_parse(sys_env.area.bytes + offset, end - offset, offset, &rec)) {
        if (offset > start && sys_env.rec_count < SETUP_SYS_RECS) {
            sys_env.recs[sys_env.rec_count] = (setup_sys_rec){rec.head, rec.payload};
            sys_env.rec_count += 1u;
        }
        offset += rec.size;
    }
    posting_setup_sys_decode_reply();
}

static evstep_rc posting_setup_sys_step(uint16_t kind, const void *payload, uint32_t len, uint16_t from_sys) {
    evstep_engine engine = {.plan = &sys_env.plan, .scratch = sys_scratch, .scratch_bytes = sizeof sys_scratch};
    rawfile_origin origin = {.system = (uint16_t)(from_sys + 1u), .seq = sys_env.origin_seq};
    evstep_input input = {.system = 0, .stored = false, .origin = from_sys > 0u ? &origin : NULL,
                          .head = {.len = len, .kind = kind, .seq = sys_env.next_seq,
                                   .time_us = (int64_t)(SETUP_SYS_START_UTC + sys_env.tick_sec) * 1000000},
                          .payload = payload};
    evstep_result result;
    evstep_rc status = evstep_run(&engine, &input, &sys_env.area, &result);
    if (status == EVSTEP_DONE || status == EVSTEP_REFUSED) {
        sys_env.next_seq = result.next_seq;
        if (from_sys > 0u) sys_env.origin_seq += 1u;
        posting_setup_sys_collect(result.start, result.bytes);
    }
    return status;
}

static bool posting_setup_sys_open(void) {
    evwire_report report;
    evplan_args args;
    ev_started started = {.starts = 1u};
    memset(&sys_env, 0, sizeof sys_env);
    memset(sys_area, 0, sizeof sys_area);
    memset(sys_scratch, 0, sizeof sys_scratch);
    sys_env.systems[0] = &posting_system;
    sys_env.systems[1] = &setup_sys_venue;
    sys_env.systems[2] = &setup_sys_front;
    sys_env.systems[3] = &posting_inbox_stub;
    sys_env.app = (ev_application){.name = "posting_setup_test", .systems = sys_env.systems, .system_count = 4,
                                   .routes = setup_sys_routes, .route_count = 20};
    args = (evplan_args){.application = &sys_env.app, .mode = EVWIRE_STRICT,
                         .tables = {.kinds = sys_env.kinds, .kind_cap = SETUP_SYS_KINDS,
                                    .refs = sys_env.refs, .ref_cap = SETUP_SYS_REFS,
                                    .instances = sys_env.instances, .instance_cap = SETUP_SYS_INSTANCES}};
    sys_env.area = (evstep_area){.bytes = sys_area, .used = 0, .cap = sizeof sys_area};
    sys_env.next_seq = 1u;
    sys_env.origin_seq = 1u;
    if (evplan_build(&sys_env.plan, &args, &report) != EVPLAN_OK) return false;
    return posting_setup_sys_step(EV_KIND_STARTED, &started, sizeof started, 0u) == EVSTEP_DONE;
}

static void posting_setup_sys_add_person(ctest_t *test, uint32_t person, const char *name, const char *email) {
    people_added item = {.person = person, .name_bytes = (uint16_t)strlen(name), .email_bytes = (uint16_t)strlen(email)};
    memcpy(sys_buf, &item, sizeof item);
    memcpy(sys_buf + sizeof item, name, item.name_bytes);
    memcpy(sys_buf + sizeof item + item.name_bytes, email, item.email_bytes);
    CHECK_EQ_I64(test, posting_setup_sys_step(POSTING_FOREIGN_PEOPLE_ADDED, sys_buf,
                                              (uint32_t)sizeof item + item.name_bytes + item.email_bytes, 1u), EVSTEP_DONE);
}
static void posting_setup_sys_seed_owner(ctest_t *test, const char *email) {
    people_owners_seeded item = {.count = 1u, .email_1_bytes = (uint8_t)strlen(email)};
    memcpy(sys_buf, &item, sizeof item);
    memcpy(sys_buf + sizeof item, email, item.email_1_bytes);
    CHECK_EQ_I64(test, posting_setup_sys_step(POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, sys_buf,
                                              (uint32_t)sizeof item + item.email_1_bytes, 1u), EVSTEP_DONE);
}

static uint32_t posting_setup_sys_reply_count(void) {
    return posting_setup_sys_count(EDITORIAL_CALL_REPLY) + posting_setup_sys_count(CHANNELS_CALL_REPLY) +
           posting_setup_sys_count(ASSIST_CALL_REPLY);
}

static void posting_setup_sys_ask(ctest_t *test, const setup_sys_call *spec) {
    uint32_t args_len = (uint32_t)strlen(spec->args);
    call_request req = {.ticket = {.conn = sys_env.next_seq, .person = spec->person,
                                   .tool = spec->tool, .caller = spec->caller},
                        .starts = 1u, .address = {.system = 1u, .slot = spec->slot}, .args_bytes = args_len};
    memcpy(sys_buf, &req, sizeof req);
    memcpy(sys_buf + sizeof req, spec->args, args_len);
    CHECK_EQ_I64(test, posting_setup_sys_step(POSTING_FOREIGN_CALL_REQUEST_7, sys_buf,
                                              (uint32_t)sizeof req + args_len, 2u), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_setup_sys_reply_count(), 1u);
}

static void posting_setup_sys_hex(const uint8_t *bytes, size_t len, char *out) {
    static const char digits[16] = "0123456789abcdef";
    for (size_t idx = 0u; idx < len; idx++) {
        out[idx * 2u] = digits[(bytes[idx] >> 4) & 0x0Fu];
        out[idx * 2u + 1u] = digits[bytes[idx] & 0x0Fu];
    }
    out[len * 2u] = '\0';
}

static void posting_setup_sys_tick(ctest_t *test, uint16_t kind, uint32_t advance_s) {
    clock_tick tick;
    sys_env.tick_sec += advance_s;
    tick = (clock_tick){.at_s = sys_env.tick_sec, .missed = advance_s > 0u ? advance_s - 1u : 0u};
    CHECK_EQ_I64(test, posting_setup_sys_step(kind, &tick, sizeof tick, 0u), EVSTEP_DONE);
}

static const void *posting_setup_sys_state(const char *selector) {
    uint32_t bytes = 0u;
    return evplan_state(&sys_env.plan, 0u, evplan_selector_named(&sys_env.plan, 0u, selector), &bytes);
}

static void posting_setup_sys_configure_full(ctest_t *test) {
    posting_setup_sys_ask(test, &(setup_sys_call){
        .slot = EDITORIAL_SCOPE, .tool = 11u, .caller = 1u, .person = 1u,
        .args = "{\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,"
                "\"enabled\":true,\"text_max_chars\":2200,\"langs\":[\"en\"],\"name\":\"bot_main\"}"});
    CHECK_EQ_U64(test, sys_env.reply_err, 0u);
    posting_setup_sys_ask(test, &(setup_sys_call){
        .slot = EDITORIAL_SCOPE, .tool = 10u, .caller = 1u, .person = 1u,
        .args = "{\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"bot_main\"}"});
    CHECK_EQ_U64(test, sys_env.reply_err, 0u);
    posting_setup_sys_ask(test, &(setup_sys_call){
        .slot = EDITORIAL_SCOPE, .tool = 12u, .caller = 1u, .person = 1u,
        .args = "{\"route_id\":1,\"channel\":1,\"brand\":1,\"kind_mask\":15,\"enabled\":true,\"lang\":\"en\"}"});
    CHECK_EQ_U64(test, sys_env.reply_err, 0u);
    posting_setup_sys_ask(test, &(setup_sys_call){
        .slot = EDITORIAL_SCOPE, .tool = 13u, .caller = 1u, .person = 1u,
        .args = "{\"route_id\":0,\"channel\":1,\"destinations\":[{\"kind\":1,\"value\":\"-1009998887776\"}]}"});
    CHECK_EQ_U64(test, sys_env.reply_err, 0u);
    posting_setup_sys_ask(test, &(setup_sys_call){
        .slot = EDITORIAL_SCOPE, .tool = 16u, .caller = 1u, .person = 1u,
        .args = "{\"person\":2,\"role\":2}"});
    CHECK_EQ_U64(test, sys_env.reply_err, 0u);
    posting_setup_sys_ask(test, &(setup_sys_call){
        .slot = EDITORIAL_SCOPE, .tool = 17u, .caller = 1u, .person = 1u,
        .args = "{\"person\":3,\"enabled\":true}"});
    CHECK_EQ_U64(test, sys_env.reply_err, 0u);
}

static void posting_setup_sys_event_draft(ctest_t *test, uint32_t num, const char *desc, uint8_t post_id[16]) {
    uint8_t event_id[16] = {0};
    calendar_event_content_set content = {.description_en_bytes = (uint16_t)strlen(desc)};
    calendar_event_set item = {.start_utc = SETUP_SYS_START_UTC + 7200, .end_utc = SETUP_SYS_START_UTC + 14400,
                               .brand = 1u, .status = 1u, .kind = 0u};
    event_id[0] = 0xE7u; event_id[15] = (uint8_t)(num & 0xFFu);
    memcpy(content.event_id, event_id, 16u); memcpy(sys_buf, &content, sizeof content);
    memcpy(sys_buf + sizeof content, desc, content.description_en_bytes);
    CHECK_EQ_I64(test, posting_setup_sys_step(POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, sys_buf,
                                              (uint32_t)sizeof content + content.description_en_bytes, 1u), EVSTEP_DONE);
    memcpy(item.event_id, event_id, 16u);
    CHECK_EQ_I64(test, posting_setup_sys_step(POSTING_FOREIGN_CALENDAR_EVENT_SET, &item, sizeof item, 1u), EVSTEP_DONE);
    CHECK(test, drafting_post_id(event_id, 1u, "en", post_id));
}

static void posting_setup_sys_approve_and_schedule(ctest_t *test, const uint8_t post_id[16], int64_t due_utc) {
    const posts_state *posts = posting_setup_sys_state("editorial.posts");
    char hex_post[33], hex_hash[65];
    posting_setup_sys_hex(post_id, 16u, hex_post);
    posting_setup_sys_hex(posts_find(posts, post_id)->content_hash, 32u, hex_hash);
    (void)snprintf(sys_json, sizeof sys_json, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}", hex_post, hex_hash);
    posting_setup_sys_ask(test, &(setup_sys_call){.slot = EDITORIAL_SCOPE, .tool = 3u, .caller = 1u,
                                                  .person = 3u, .args = sys_json});
    CHECK_EQ_U64(test, sys_env.reply_err, 0u);
    (void)snprintf(sys_json, sizeof sys_json, "{\"post_id\":\"%s\",\"due_utc\":%lld}",
                   hex_post, (long long)due_utc);
    posting_setup_sys_ask(test, &(setup_sys_call){.slot = EDITORIAL_SCOPE, .tool = 7u, .caller = 1u,
                                                  .person = 2u, .args = sys_json});
    CHECK_EQ_U64(test, sys_env.reply_err, 0u);
}

void posting_setup_sys_check_tool_rows(ctest_t *test, const declare_table *editorial, const declare_table *channels, const declare_table *assist);

static void t_posting_setup_sys_tables_and_dispatch_once(ctest_t *test) {
    const declare_state *ed_init = posting_system.subsystems[0].instances[8].initial;
    const declare_state *ch_init = posting_system.subsystems[1].instances[11].initial;
    const declare_state *as_init = posting_system.subsystems[2].instances[3].initial;
    CHECK_EQ_I64(test, declare_table_check(&ed_init->table), DECLARE_FINE);
    CHECK_EQ_I64(test, declare_table_check(&ch_init->table), DECLARE_FINE);
    CHECK_EQ_I64(test, declare_table_check(&as_init->table), DECLARE_FINE);
    posting_setup_sys_check_tool_rows(test, &ed_init->table, &ch_init->table, &as_init->table);
    CHECK(test, posting_setup_sys_open());
    for (uint16_t tool = 0u; tool <= 18u; tool++) {
        posting_setup_sys_ask(test, &(setup_sys_call){.slot = EDITORIAL_SCOPE, .tool = tool, .caller = 1u,
                                                      .person = 1u, .args = "{}"});
    }
    for (uint16_t tool = 0u; tool <= 2u; tool++) {
        posting_setup_sys_ask(test, &(setup_sys_call){.slot = CHANNELS_SCOPE, .tool = tool, .caller = 1u,
                                                      .person = 1u, .args = "{}"});
    }
    for (uint16_t tool = 0u; tool <= 7u; tool++) {
        posting_setup_sys_ask(test, &(setup_sys_call){.slot = ASSIST_SCOPE, .tool = tool, .caller = 1u,
                                                      .person = 1u, .args = "{}"});
    }
}

static void t_posting_setup_sys_non_owner_refused_every_action(ctest_t *test) {
    CHECK(test, posting_setup_sys_open());
    posting_setup_sys_add_person(test, 1u, "Owner", "owner@venue-example.test");
    posting_setup_sys_add_person(test, 2u, "Staff", "staff@venue-example.test");
    posting_setup_sys_seed_owner(test, "owner@venue-example.test");
    for (uint16_t tool = 9u; tool <= 18u; tool++) {
        posting_setup_sys_ask(test, &(setup_sys_call){.slot = EDITORIAL_SCOPE, .tool = tool, .caller = 1u,
                                                      .person = 2u, .args = "{}"});
        CHECK_EQ_U64(test, sys_env.reply_err, 1u);
        posting_setup_sys_ask(test, &(setup_sys_call){.slot = EDITORIAL_SCOPE, .tool = tool, .caller = 2u,
                                                      .person = 1u, .args = "{}"});
        CHECK_EQ_U64(test, sys_env.reply_err, 1u);
    }
    for (uint16_t tool = 0u; tool <= 2u; tool++) {
        posting_setup_sys_ask(test, &(setup_sys_call){.slot = CHANNELS_SCOPE, .tool = tool, .caller = 1u,
                                                      .person = 2u, .args = "{}"});
        CHECK_EQ_U64(test, sys_env.reply_err, 1u);
    }
    for (uint16_t tool = 3u; tool <= 7u; tool++) {
        posting_setup_sys_ask(test, &(setup_sys_call){.slot = ASSIST_SCOPE, .tool = tool, .caller = 3u,
                                                      .person = 1u, .args = "{}"});
        CHECK_EQ_U64(test, sys_env.reply_err, 1u);
    }
}

static void t_posting_setup_sys_empty_to_draft_and_approve(ctest_t *test) {
    uint8_t post_id[16];
    const posts_state *posts;
    CHECK(test, posting_setup_sys_open());
    posting_setup_sys_add_person(test, 1u, "Owner", "owner@venue-example.test");
    posting_setup_sys_seed_owner(test, "owner@venue-example.test");
    posting_setup_sys_configure_full(test);
    posting_setup_sys_ask(test, &(setup_sys_call){.slot = EDITORIAL_SCOPE, .tool = 9u, .caller = 1u,
                                                  .person = 1u, .args = "{}"});
    CHECK_EQ_U64(test, sys_env.reply_err, 0u);
    CHECK(test, strstr(sys_env.reply_text, "-1009998887776") == NULL);
    CHECK(test, strstr(sys_env.reply_text, "route=1") != NULL);
    posting_setup_sys_event_draft(test, 1u, "Friday opening night", post_id);
    posting_setup_sys_approve_and_schedule(test, post_id, SETUP_SYS_START_UTC + 100);
    posts = posting_setup_sys_state("editorial.posts");
    CHECK_EQ_U64(test, posts_find(posts, post_id)->state, 4u);
}

static void posting_setup_sys_verify_switch_prereqs(ctest_t *test) {
    posting_setup_sys_ask(test, &(setup_sys_call){
        .slot = CHANNELS_SCOPE, .tool = 1u, .caller = 1u, .person = 1u,
        .args = "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"});
    CHECK_EQ_U64(test, sys_env.reply_err, 1u);
    posting_setup_sys_configure_full(test);
    posting_setup_sys_ask(test, &(setup_sys_call){
        .slot = CHANNELS_SCOPE, .tool = 1u, .caller = 1u, .person = 1u,
        .args = "{\"channel\":1,\"enabled\":true}"});
    CHECK_EQ_U64(test, sys_env.reply_err, 1u);
    posting_setup_sys_ask(test, &(setup_sys_call){
        .slot = CHANNELS_SCOPE, .tool = 1u, .caller = 1u, .person = 1u,
        .args = "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"});
    CHECK_EQ_U64(test, sys_env.reply_err, 0u);
}

static uint32_t posting_setup_sys_drive_send(ctest_t *test) {
    uint32_t sent = 0u;
    for (uint32_t step = 0u; step < 3u; step++) {
        posting_setup_sys_tick(test, EDITORIAL_CLOCK_TICK, 5u);
        sent += posting_setup_sys_count(CHANNELS_OUTCALL_REQUEST);
        posting_setup_sys_tick(test, CHANNELS_CLOCK_TICK, 1u);
        sent += posting_setup_sys_count(CHANNELS_OUTCALL_REQUEST);
    }
    return sent;
}

static void posting_setup_sys_replay_check(ctest_t *test) {
    uint32_t offset = 0u;
    rawfile_record rec;
    const chan_sync_book *sync;
    const posting_setup_state *owners;
    evplan_clear_states(&sys_env.plan, 0u);
    while (offset < sys_env.area.used &&
           rawfile_parse(sys_env.area.bytes + offset, sys_env.area.used - offset, offset, &rec)) {
        evstep_fold(&sys_env.plan, 0u, &rec.head, rec.payload);
        offset += rec.size;
    }
    sync = posting_setup_sys_state("channels.sync");
    owners = posting_setup_sys_state("editorial.setup_owners");
    CHECK_EQ_U64(test, sync->channels[0].switch_on, 0u);
    CHECK(test, posting_setup_audit_total(owners) >= 6u);
}

static void t_posting_setup_sys_switch_reactor_and_restart(ctest_t *test) {
    uint8_t post_one[16], post_two[16];
    CHECK(test, posting_setup_sys_open());
    posting_setup_sys_add_person(test, 1u, "Owner", "owner@venue-example.test");
    posting_setup_sys_seed_owner(test, "owner@venue-example.test");
    posting_setup_sys_verify_switch_prereqs(test);
    posting_setup_sys_event_draft(test, 1u, "First live post", post_one);
    posting_setup_sys_approve_and_schedule(test, post_one, SETUP_SYS_START_UTC + 10);
    posting_setup_sys_tick(test, EDITORIAL_CLOCK_TICK, 10u);
    CHECK_EQ_U64(test, posting_setup_sys_drive_send(test), 1u);
    posting_setup_sys_ask(test, &(setup_sys_call){.slot = CHANNELS_SCOPE, .tool = 1u, .caller = 1u,
                                                  .person = 1u, .args = "{\"channel\":1,\"enabled\":false}"});
    CHECK_EQ_U64(test, sys_env.reply_err, 0u);
    posting_setup_sys_event_draft(test, 2u, "Second held post", post_two);
    posting_setup_sys_approve_and_schedule(test, post_two, SETUP_SYS_START_UTC + sys_env.tick_sec + 5u);
    posting_setup_sys_tick(test, EDITORIAL_CLOCK_TICK, 5u);
    CHECK_EQ_U64(test, posting_setup_sys_drive_send(test), 0u);
    CHECK(test, chan_sync_waiting(posting_setup_sys_state("channels.sync"), 1u).switch_off >= 1u);
    posting_setup_sys_replay_check(test);
}
static void t_posting_setup_sys_show_blob_when_long(ctest_t *test) {
    CHECK(test, posting_setup_sys_open());
    posting_setup_sys_add_person(test, 1u, "Owner", "owner@venue-example.test");
    posting_setup_sys_seed_owner(test, "owner@venue-example.test");
    for (uint32_t route = 1u; route <= 64u; route++) {
        (void)snprintf(sys_json, sizeof sys_json,
                       "{\"route_id\":%u,\"channel\":1,\"brand\":1,\"kind_mask\":15,\"enabled\":true,\"lang\":\"en\"}",
                       route);
        posting_setup_sys_ask(test, &(setup_sys_call){.slot = EDITORIAL_SCOPE, .tool = 12u, .caller = 1u,
                                                      .person = 1u, .args = sys_json});
        CHECK_EQ_U64(test, sys_env.reply_err, 0u);
    }
    posting_setup_sys_ask(test, &(setup_sys_call){.slot = EDITORIAL_SCOPE, .tool = 9u, .caller = 1u,
                                                  .person = 1u, .args = "{\"section\":\"routes\"}"});
    CHECK_EQ_U64(test, posting_setup_sys_count(EDITORIAL_IO_BLOB_PART), 1u);
    CHECK_EQ_U64(test, posting_setup_sys_count(EDITORIAL_IO_BLOB_CLOSE), 1u);
    CHECK(test, strstr(sys_env.reply_text, "setup_show_blob: ") != NULL);
}
static void t_posting_setup_sys_route_story_applies_and_replays(ctest_t *test) {
    uint32_t offset = 0u;
    rawfile_record rec;
    const posting_content_state *content;
    CHECK(test, posting_setup_sys_open());
    posting_setup_sys_add_person(test, 1u, "Owner", "owner@venue-example.test");
    posting_setup_sys_seed_owner(test, "owner@venue-example.test");
    posting_setup_sys_ask(test, &(setup_sys_call){.slot = EDITORIAL_SCOPE, .tool = 18u, .caller = 1u,
        .person = 1u, .args = "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":1,\"story\":true}"});
    CHECK_EQ_U64(test, sys_env.reply_err, 0u);
    CHECK_EQ_U64(test, posting_setup_sys_count(EDITORIAL_ROUTE_STORY_SET), 1u);
    content = posting_setup_sys_state("posting.content");
    CHECK_EQ_U64(test, content->route_story[0], 2u);
    evplan_clear_states(&sys_env.plan, 0u);
    while (offset < sys_env.area.used &&
           rawfile_parse(sys_env.area.bytes + offset, sys_env.area.used - offset, offset, &rec)) {
        evstep_fold(&sys_env.plan, 0u, &rec.head, rec.payload);
        offset += rec.size;
    }
    content = posting_setup_sys_state("posting.content");
    CHECK_EQ_U64(test, content->route_story[0], 2u);
}

CTEST_SUITE("posting_setup_system", {"tables_and_dispatch_once", t_posting_setup_sys_tables_and_dispatch_once},
            {"non_owner_refused_every_action", t_posting_setup_sys_non_owner_refused_every_action},
            {"empty_to_draft_and_approve", t_posting_setup_sys_empty_to_draft_and_approve},
            {"switch_reactor_and_restart", t_posting_setup_sys_switch_reactor_and_restart},
            {"show_blob_when_long", t_posting_setup_sys_show_blob_when_long},
            {"route_story_applies_and_replays", t_posting_setup_sys_route_story_applies_and_replays})
