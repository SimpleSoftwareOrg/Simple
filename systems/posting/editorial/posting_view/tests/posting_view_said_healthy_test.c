#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static const uint64_t healthy_look_conn = 13835058055282163719u;

static posting_view_bench healthy_bench;
static posting_ask_state healthy_ask_state;
static schedule_state healthy_schedule;
static evtest_kit healthy_kit;
static _Alignas(16) unsigned char healthy_area[262144];
static _Alignas(16) unsigned char healthy_journal[262144];
static _Alignas(16) unsigned char healthy_room[sizeof(posting_ask_scratch) * 2u];
static _Alignas(8) unsigned char healthy_req_buf[CALL_REQUEST_BYTES + 256u];
static char healthy_args[160];
static char healthy_digits[ROWS_DIGITS_BYTES];
static char healthy_json[65536];
static char healthy_clean[32768];
static _Alignas(16) unsigned char healthy_arena_mem[65536];
static json_writer_t healthy_writer;
static rows_data healthy_data;

static const ev_selector healthy_posts_sel[] = {{.name = "editorial.posts", .bytes = sizeof(posts_state)}};
static const ev_selector healthy_pubs_sel[] = {{.name = "editorial.publications", .bytes = sizeof(publications_book)}};
static const ev_selector healthy_draft_sel[] = {{.name = "editorial.drafting", .bytes = sizeof(drafting_state)}};
static const ev_selector healthy_rules_sel[] = {{.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_selector healthy_content_sel[] = {{.name = "posting.content", .bytes = sizeof(posting_content_state)}};
static const ev_selector healthy_sched_sel[] = {{.name = "editorial.schedule", .bytes = sizeof(schedule_state)}};
static const ev_selector healthy_week_sel[] = {{.name = "editorial.week_batch", .bytes = sizeof(week_batch_state)}};
static const ev_selector healthy_follow_sel[] = {{.name = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)}};
static const ev_selector healthy_marks_sel[] = {{.name = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)}};
static const ev_selector healthy_alerts_sel[] = {{.name = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)}};

static const ev_module healthy_posts_mod = {
    .name = "editorial.posts", .selectors = healthy_posts_sel, .selector_count = 1u, .state_bytes = sizeof(posts_state)};
static const ev_module healthy_pubs_mod = {
    .name = "editorial.publications", .selectors = healthy_pubs_sel, .selector_count = 1u, .state_bytes = sizeof(publications_book)};
static const ev_module healthy_draft_mod = {
    .name = "editorial.drafting", .selectors = healthy_draft_sel, .selector_count = 1u, .state_bytes = sizeof(drafting_state)};
static const ev_module healthy_rules_mod = {
    .name = "editorial.rules", .selectors = healthy_rules_sel, .selector_count = 1u, .state_bytes = sizeof(rules_state)};
static const ev_module healthy_content_mod = {
    .name = "posting.content", .selectors = healthy_content_sel, .selector_count = 1u, .state_bytes = sizeof(posting_content_state)};
static const ev_module healthy_sched_mod = {
    .name = "editorial.schedule", .selectors = healthy_sched_sel, .selector_count = 1u, .state_bytes = sizeof(schedule_state)};
static const ev_module healthy_week_mod = {
    .name = "editorial.week_batch", .selectors = healthy_week_sel, .selector_count = 1u, .state_bytes = sizeof(week_batch_state)};
static const ev_module healthy_follow_mod = {
    .name = "editorial.pub_follow", .selectors = healthy_follow_sel, .selector_count = 1u, .state_bytes = sizeof(pub_follow_state)};
static const ev_module healthy_marks_mod = {
    .name = "editorial.pub_marks", .selectors = healthy_marks_sel, .selector_count = 1u, .state_bytes = sizeof(pub_marks_state)};
static const ev_module healthy_alerts_mod = {
    .name = "editorial.posting_alerts", .selectors = healthy_alerts_sel, .selector_count = 1u, .state_bytes = sizeof(posting_alerts_state)};

static const ev_kind_ref healthy_inputs[] = {{EDITORIAL_CALL_ASKED, &call_asked_entry}};
static ev_instance healthy_instances[11];
static ev_instance healthy_shared[1];

typedef struct healthy_row {
    rows_place place;
    const json_value_t *notes;
    core_str_t unread;
    core_str_t can_approve;
    core_str_t hash;
} healthy_row;

static core_str_t healthy_clean_fn(void *ctx, uint8_t kind, core_str_t text) {
    (void)ctx;
    (void)kind;
    return text;
}

static bool healthy_has_note(const json_value_t *notes, const char *want_id) {
    size_t count = json_len(notes);
    for (size_t index = 0u; index < count; index++) {
        core_str_t got = {NULL, 0u};
        if (json_get_str(json_obj_get(json_at(notes, index), core_str_from_cstr("id")), &got) &&
            core_str_eq(got, core_str_from_cstr(want_id))) {
            return true;
        }
    }
    return false;
}

static void healthy_fill_instances(void) {
    healthy_instances[0] = (ev_instance){.module = &posting_ask_module, .state = &healthy_ask_state, .state_bytes = sizeof healthy_ask_state};
    healthy_instances[1] = (ev_instance){.module = &healthy_posts_mod, .state = posting_view_bench_posts(), .state_bytes = sizeof(posts_state)};
    healthy_instances[2] = (ev_instance){.module = &healthy_pubs_mod, .state = posting_view_bench_pubs(), .state_bytes = sizeof(publications_book)};
    healthy_instances[3] = (ev_instance){.module = &healthy_draft_mod, .state = posting_view_bench_drafting(), .state_bytes = sizeof(drafting_state)};
    healthy_instances[4] = (ev_instance){.module = &healthy_rules_mod, .state = posting_view_bench_rules(), .state_bytes = sizeof(rules_state)};
    healthy_instances[5] = (ev_instance){.module = &healthy_sched_mod, .state = &healthy_schedule, .state_bytes = sizeof(schedule_state)};
    healthy_instances[6] = (ev_instance){.module = &healthy_week_mod, .state = posting_view_bench_week_batch(), .state_bytes = sizeof(week_batch_state)};
    healthy_instances[7] = (ev_instance){.module = &healthy_follow_mod, .state = posting_view_bench_follow(), .state_bytes = sizeof(pub_follow_state)};
    healthy_instances[8] = (ev_instance){.module = &healthy_marks_mod, .state = posting_view_bench_marks(), .state_bytes = sizeof(pub_marks_state)};
    healthy_instances[9] = (ev_instance){.module = &healthy_alerts_mod, .state = posting_view_bench_alerts(), .state_bytes = sizeof(posting_alerts_state)};
    healthy_instances[10] = (ev_instance){.module = &healthy_content_mod,
                                          .state = posting_view_bench_content(),
                                          .state_bytes = sizeof(posting_content_state)};
    healthy_shared[0] = healthy_instances[10];
}

static bool healthy_open_ask(ctest_t *test) {
    evwire_report report;
    static ev_subsystem sub;
    evtest_config cfg;
    evtest_kit_config extra;
    memset(&healthy_ask_state, 0, sizeof healthy_ask_state);
    schedule_init(&healthy_schedule);
    healthy_fill_instances();
    sub = (ev_subsystem){.name = "editorial", .catalog = &editorial_catalog, .instances = healthy_instances, .instance_count = 10u};
    cfg = (evtest_config){.system_name = "posting", .subsystem = &sub, .shared = healthy_shared, .shared_count = 1u,
                          .foreign = &posting_foreign, .module = "editorial.posting_ask", .area = healthy_area,
                          .area_bytes = sizeof healthy_area, .scratch = healthy_room,
                          .scratch_bytes = sizeof healthy_room, .system_number = 1u};
    extra = (evtest_kit_config){.journal = healthy_journal, .journal_bytes = sizeof healthy_journal,
                                .step_bytes = 131072u, .inputs = healthy_inputs, .input_count = 1u};
    CHECK_EQ_I64(test, evtest_kit_open(&healthy_kit, &cfg, &extra, &report), EVTEST_OK);
    healthy_ask_state.access.editors[0] = (posting_ask_editor){.person = 9u, .role = 1u, .used = 1u};
    healthy_ask_state.access.editor_count = 1u;
    healthy_ask_state.access.approvers[0] = (posting_ask_approver){.person = 9u, .enabled = 1u, .used = 1u};
    healthy_ask_state.access.approver_count = 1u;
    return true;
}

static bool healthy_find_answered(editorial_posting_answered *answer) {
    uint32_t count = evtest_output_count(&healthy_kit.bench);
    for (uint32_t idx = 0u; idx < count; idx++) {
        ev_head head;
        const unsigned char *bytes = NULL;
        if (evtest_output(&healthy_kit.bench, idx, &head, &bytes) &&
            head.kind == EDITORIAL_POSTING_ANSWERED && head.len >= sizeof *answer) {
            memcpy(answer, bytes, sizeof *answer);
            return true;
        }
    }
    return false;
}

static bool healthy_call_approve(const uint8_t post_id[EDITORIAL_ID_BYTES], core_str_t hash,
                                 editorial_posting_answered *answer) {
    char id_hex[33];
    uint32_t safe_len = 0u;
    call_request req = {.ticket = {.conn = 1u, .person = 9u, .tool = POSTING_TOOL_APPROVE, .caller = 1u},
                        .starts = 100u, .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    evtest_event event = {.kind = EDITORIAL_CALL_ASKED, .payload = healthy_req_buf,
                          .time_us = (int64_t)POSTING_VIEW_SHOW_KIT_NOW * 1000000};
    if (hash.len != 64u) return false;
    posting_view_bench_hex(post_id, EDITORIAL_ID_BYTES, id_hex);
    memcpy(healthy_args, "{\"post_id\":\"", 12u);
    memcpy(healthy_args + 12u, id_hex, 32u);
    memcpy(healthy_args + 44u, "\",\"content_hash\":\"", 18u);
    memcpy(healthy_args + 62u, hash.ptr, 64u);
    memcpy(healthy_args + 126u, "\"}", 3u);
    if (!core_narrow_u32(strlen(healthy_args), &safe_len)) return false;
    req.args_bytes = safe_len;
    memcpy(healthy_req_buf, &req, sizeof req);
    memcpy(healthy_req_buf + sizeof req, healthy_args, safe_len);
    event.len = (uint32_t)sizeof req + safe_len;
    if (evtest_kit_step(&healthy_kit, &event) != EVTEST_OK) return false;
    return healthy_find_answered(answer);
}

static bool healthy_render_row(ctest_t *test, core_arena_t *arena, healthy_row *row) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = healthy_look_conn, .person = 1u, .caller = 1u},
                                               .address = {.system = 1u, .slot = 1u}},
                                      .action = POSTING_TOOL_SHOW, .outcome = 1u, .has_blob = 1u};
    ev_head head;
    const unsigned char *payload = NULL;
    rows_words words = {.place = healthy_clean, .capacity = sizeof healthy_clean,
                        .shown = healthy_clean_fn, .broken = core_str_from_cstr("?")};
    core_buf_t out;
    const json_value_t *root = NULL;
    *row = (healthy_row){0};
    posting_view_bench_id(ans.post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    if (posting_view_bench_render(&healthy_bench, &ans, NULL, 0u) != EVTEST_OK) return false;
    if (!evtest_output(&healthy_bench.kit.bench, 0u, &head, &payload) || head.len < CALL_REPLY_BYTES) return false;
    if (!rows_data_open(&healthy_data, payload + CALL_REPLY_BYTES, head.len - CALL_REPLY_BYTES,
                        &posting_columns_show_table)) return false;
    if (!rows_data_next(&healthy_data, &row->place)) return false;
    (void)core_buf_init(&out, healthy_json, sizeof healthy_json);
    CHECK(test, json_w_init(&healthy_writer, &out));
    CHECK(test, rows_data_write(&healthy_data, row->place, &words, &healthy_writer));
    (void)core_arena_init(arena, healthy_arena_mem, sizeof healthy_arena_mem);
    CHECK_EQ_I64(test, json_parse(arena, core_buf_str(&out), NULL, (json_output_t){&root, NULL}), JSON_OK);
    row->notes = json_obj_get(root, core_str_from_cstr("notes"));
    row->unread = rows_data_text(&healthy_data, row->place, core_str_from_cstr("unread"), healthy_digits);
    row->hash = rows_data_text(&healthy_data, row->place, core_str_from_cstr("hash"), healthy_digits);
    return true;
}

static void healthy_seed_no_event(void) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    posting_approval_mark_no_event(entry->event_id);
    posting_approval_mark_no_event(held->event_id);
    entry->event_start_utc = 0;
    held->event_start_utc = 0;
    posting_view_bench_content()->events[0].used = 0u;
    entry->origin = EDITORIAL_ORIGIN_PERSON;
    entry->editor = 9u;
}

static void healthy_check_case(ctest_t *test, posting_view_show_kit_case which, bool no_event) {
    core_arena_t arena;
    healthy_row row;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    editorial_posting_answered answer;
    CHECK(test, healthy_open_ask(test));
    CHECK(test, posting_view_show_kit_open(&healthy_bench));
    posting_view_show_kit_seed(which);
    if (no_event) healthy_seed_no_event();
    CHECK(test, healthy_render_row(test, &arena, &row));
    CHECK_EQ_MEM(test, row.unread.ptr, row.unread.len, "0", 1u);
    row.can_approve = rows_data_text(&healthy_data, row.place, core_str_from_cstr("can_approve"), healthy_digits);
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    if (healthy_call_approve(post_id, row.hash, &answer) && answer.outcome == POSTING_OUTCOME_OK) {
        CHECK_EQ_MEM(test, row.can_approve.ptr, row.can_approve.len,
                     which == SHOW_KIT_CHANGE_NO_EDIT ? "0" : "1", 1u);
    }
}

static void t_healthy_ten_cases(ctest_t *test) {
    static const posting_view_show_kit_case cases[9] = {
        SHOW_KIT_DRAFT_READY, SHOW_KIT_DRAFT_TYPED, SHOW_KIT_CHANGE_CAN_EDIT,
        SHOW_KIT_CHANGE_NO_EDIT, SHOW_KIT_CHANNEL_STOPPED, SHOW_KIT_CHANNEL_OFF,
        SHOW_KIT_CHANNEL_MANUAL, SHOW_KIT_NO_TEXT, SHOW_KIT_CYRILLIC_8192};
    for (uint32_t idx = 0u; idx < 9u; idx++) {
        healthy_check_case(test, cases[idx], false);
    }
    healthy_check_case(test, SHOW_KIT_DRAFT_READY, true);
}

static void t_no_event_vs_missing(ctest_t *test) {
    core_arena_t arena;
    healthy_row row;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    char saved_hash[65];
    editorial_posting_answered answer;
    CHECK(test, healthy_open_ask(test));
    CHECK(test, posting_view_show_kit_open(&healthy_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    healthy_seed_no_event();
    CHECK(test, healthy_render_row(test, &arena, &row));
    CHECK_EQ_MEM(test, row.unread.ptr, row.unread.len, "0", 1u);
    CHECK(test, healthy_has_note(row.notes, "no_event"));
    CHECK(test, healthy_open_ask(test));
    CHECK(test, posting_view_show_kit_open(&healthy_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    CHECK(test, healthy_render_row(test, &arena, &row));
    memcpy(saved_hash, row.hash.ptr, 64u);
    saved_hash[64] = '\0';
    posting_view_bench_content()->events[0].used = 0u;
    CHECK(test, healthy_render_row(test, &arena, &row));
    CHECK_EQ_MEM(test, row.unread.ptr, row.unread.len, "60", 2u);
    row.can_approve = rows_data_text(&healthy_data, row.place, core_str_from_cstr("can_approve"), healthy_digits);
    CHECK_EQ_MEM(test, row.can_approve.ptr, row.can_approve.len, "0", 1u);
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    CHECK(test, healthy_call_approve(post_id, (core_str_t){saved_hash, 64u}, &answer));
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_REFUSED);
}

CTEST_SUITE("posting_view_said_healthy",
            {"healthy", t_healthy_ten_cases},
            {"no_event_vs_missing", t_no_event_vs_missing})
