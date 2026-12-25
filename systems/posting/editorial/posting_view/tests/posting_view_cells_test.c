#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_oracle.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"
#include "systems/posting/foreign/posting_foreign.h"

static const uint64_t view_cells_look_conn = 13835058055282163719u;

static posting_view_bench view_cells_bench;
static posting_view_scratch view_cells_scratch;
static posting_parts view_cells_parts;
static char view_cells_sheet_buf[POSTING_VIEW_SHOW_MAX];
static char view_cells_digits[ROWS_DIGITS_BYTES];
static rows_data view_cells_data;
static posting_ask_state view_cells_ask_state;
static schedule_state view_cells_schedule;
static evtest_kit view_cells_ask_kit;
static _Alignas(16) unsigned char view_cells_area[262144];
static _Alignas(16) unsigned char view_cells_journal[262144];
static _Alignas(16) unsigned char view_cells_room[sizeof(posting_ask_scratch) * 2u];
static _Alignas(8) unsigned char view_cells_req_buf[CALL_REQUEST_BYTES + 256u];
static char view_cells_args[160];

static const ev_selector view_cells_sel_posts[] = {{.name = "editorial.posts", .bytes = sizeof(posts_state)}};
static const ev_selector view_cells_sel_pubs[] = {{.name = "editorial.publications", .bytes = sizeof(publications_book)}};
static const ev_selector view_cells_sel_draft[] = {{.name = "editorial.drafting", .bytes = sizeof(drafting_state)}};
static const ev_selector view_cells_sel_rules[] = {{.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_selector view_cells_sel_content[] = {{.name = "posting.content", .bytes = sizeof(posting_content_state)}};
static const ev_selector view_cells_sel_sched[] = {{.name = "editorial.schedule", .bytes = sizeof(schedule_state)}};
static const ev_selector view_cells_sel_week[] = {{.name = "editorial.week_batch", .bytes = sizeof(week_batch_state)}};
static const ev_selector view_cells_sel_follow[] = {{.name = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)}};
static const ev_selector view_cells_sel_marks[] = {{.name = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)}};
static const ev_selector view_cells_sel_alerts[] = {{.name = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)}};

static const ev_module view_cells_mod_posts = {
    .name = "editorial.posts", .selectors = view_cells_sel_posts, .selector_count = 1u,
    .state_bytes = sizeof(posts_state)};
static const ev_module view_cells_mod_pubs = {
    .name = "editorial.publications", .selectors = view_cells_sel_pubs, .selector_count = 1u,
    .state_bytes = sizeof(publications_book)};
static const ev_module view_cells_mod_draft = {
    .name = "editorial.drafting", .selectors = view_cells_sel_draft, .selector_count = 1u,
    .state_bytes = sizeof(drafting_state)};
static const ev_module view_cells_mod_rules = {
    .name = "editorial.rules", .selectors = view_cells_sel_rules, .selector_count = 1u,
    .state_bytes = sizeof(rules_state)};
static const ev_module view_cells_mod_content = {
    .name = "posting.content", .selectors = view_cells_sel_content, .selector_count = 1u,
    .state_bytes = sizeof(posting_content_state)};
static const ev_module view_cells_mod_sched = {
    .name = "editorial.schedule", .selectors = view_cells_sel_sched, .selector_count = 1u,
    .state_bytes = sizeof(schedule_state)};
static const ev_module view_cells_mod_week = {
    .name = "editorial.week_batch", .selectors = view_cells_sel_week, .selector_count = 1u,
    .state_bytes = sizeof(week_batch_state)};
static const ev_module view_cells_mod_follow = {
    .name = "editorial.pub_follow", .selectors = view_cells_sel_follow, .selector_count = 1u,
    .state_bytes = sizeof(pub_follow_state)};
static const ev_module view_cells_mod_marks = {
    .name = "editorial.pub_marks", .selectors = view_cells_sel_marks, .selector_count = 1u,
    .state_bytes = sizeof(pub_marks_state)};
static const ev_module view_cells_mod_alerts = {
    .name = "editorial.posting_alerts", .selectors = view_cells_sel_alerts, .selector_count = 1u,
    .state_bytes = sizeof(posting_alerts_state)};

static const ev_kind_ref view_cells_inputs[] = {{EDITORIAL_CALL_ASKED, &call_asked_entry}};
static ev_instance view_cells_instances[11];
static ev_instance view_cells_shared[1];

typedef struct view_cells_reply {
    call_reply fixed;
    const unsigned char *tail;
    uint32_t tail_bytes;
} view_cells_reply;

static bool view_cells_render(uint8_t action, view_cells_reply *out) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = view_cells_look_conn, .person = 1u, .caller = 1u},
                                               .address = {.system = 1u, .slot = 1u}},
                                      .action = action, .outcome = 1u, .count = 16u, .has_blob = 1u};
    ev_head head;
    const unsigned char *payload = NULL;
    *out = (view_cells_reply){0};
    posting_view_bench_id(ans.post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    if (posting_view_bench_render(&view_cells_bench, &ans, NULL, 0u) != EVTEST_OK) return false;
    if (!evtest_output(&view_cells_bench.kit.bench, 0u, &head, &payload) || head.len < CALL_REPLY_BYTES) return false;
    memcpy(&out->fixed, payload, sizeof out->fixed);
    out->tail = payload + CALL_REPLY_BYTES;
    out->tail_bytes = head.len - CALL_REPLY_BYTES;
    return true;
}

static bool view_cells_open_show(ctest_t *test, rows_place *place) {
    view_cells_reply reply;
    CHECK(test, view_cells_render(POSTING_TOOL_SHOW, &reply));
    CHECK_EQ_U64(test, reply.fixed.is_error, 0u);
    CHECK_EQ_U64(test, reply.fixed.overflow, 0u);
    if (!rows_data_open(&view_cells_data, reply.tail, reply.tail_bytes, &posting_columns_show_table)) return false;
    *place = (rows_place){0};
    return rows_data_next(&view_cells_data, place);
}

static bool view_cells_open_waiting(ctest_t *test, rows_place *place) {
    view_cells_reply reply;
    CHECK(test, view_cells_render(POSTING_TOOL_WAITING, &reply));
    CHECK_EQ_U64(test, reply.fixed.is_error, 0u);
    if (!rows_data_open(&view_cells_data, reply.tail, reply.tail_bytes, &posting_columns_waiting_table)) return false;
    *place = (rows_place){0};
    return rows_data_next(&view_cells_data, place);
}

static core_str_t view_cells_cell(rows_place place, const char *name) {
    return rows_data_text(&view_cells_data, place, core_str_from_cstr(name), view_cells_digits);
}

static void view_cells_expect(ctest_t *test, rows_place place, const char *name, const char *want) {
    core_str_t got = view_cells_cell(place, name);
    if (want == NULL) { CHECK(test, got.ptr == NULL); return; }
    CHECK_EQ_U64(test, got.len, strlen(want));
    if (got.ptr != NULL) CHECK_EQ_MEM(test, got.ptr, got.len, want, strlen(want));
}

static void view_cells_sheet(ctest_t *test) {
    posting_view_facts facts = {
        .posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
        .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
        .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
        .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
        .week_batch = posting_view_bench_week_batch(), .schedule = &view_cells_schedule,
        .now_utc = POSTING_VIEW_SHOW_KIT_NOW};
    posting_view_buf buf = {.data = view_cells_sheet_buf, .cap = sizeof view_cells_sheet_buf - 1u, .parts = &view_cells_parts};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    view_cells_parts = (posting_parts){0};
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    CHECK(test, posting_view_show_sheet(&facts, &view_cells_scratch, post_id, &buf));
    view_cells_sheet_buf[buf.used] = '\0';
}

static void view_cells_add_gone(const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel, uint8_t checks) {
    channels_gone event = {.channel = channel, .gone_utc = POSTING_VIEW_SHOW_KIT_NOW - 60, .absent_count = checks};
    ev_head head = {.kind = CHANNELS_GONE, .len = sizeof event, .time_us = POSTING_VIEW_BENCH_BASE_US};
    memcpy(event.pub_id, pub_id, EDITORIAL_ID_BYTES);
    (void)pub_marks_fold(posting_view_bench_marks(), &head, &event);
}

static void view_cells_mark_withdrawn(const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    pub_follow_state *follow = posting_view_bench_follow();
    uint32_t slot = follow->mark_count;
    follow->marks[slot] = (pub_follow_mark){.channel = channel, .state = PUB_FOLLOW_MARK_WITHDRAWN, .used = 1u};
    memcpy(follow->marks[slot].pub_id, pub_id, EDITORIAL_ID_BYTES);
    follow->mark_count = slot + 1u;
}

static void view_cells_check_place_state(ctest_t *test, uint32_t wanted, const char *state_word) {
    core_arena_t arena;
    view_said_row_info info;
    core_str_t got = {NULL, 0u};
    CHECK(test, view_said_oracle_render(&view_cells_bench, &arena, &info));
    CHECK(test, json_get_str(json_obj_get(json_at(info.places, wanted), core_str_from_cstr("state")), &got));
    CHECK_EQ_U64(test, got.len, strlen(state_word));
    if (got.ptr != NULL) CHECK_EQ_MEM(test, got.ptr, got.len, state_word, strlen(state_word));
}

static void t_view_cells_gone_and_withdrawn_states(ctest_t *test) {
    rows_place row;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, posting_view_show_kit_open(&view_cells_bench));
    posting_view_show_kit_seed(SHOW_KIT_POSTED_ADDRESS);
    memcpy(pub_id, posting_view_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    view_cells_add_gone(pub_id, 1u, 1u);
    view_cells_sheet(test);
    CHECK(test, strstr(view_cells_sheet_buf, "state: gone, the message is no longer on the channel\n") != NULL);
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "state", "gone");
    view_cells_expect(test, row, "state_words", "Gone");
    view_cells_check_place_state(test, 0u, "gone");
    view_cells_mark_withdrawn(pub_id, 1u);
    posting_view_bench_marks()->records[0].is_certain = 1u;
    view_cells_sheet(test);
    CHECK(test, strstr(view_cells_sheet_buf, "state: gone, the service no longer has the post,") != NULL);
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "state", "gone");
    view_cells_check_place_state(test, 0u, "gone");
}

static void t_view_cells_typed_unseen_and_mark_mismatch(ctest_t *test) {
    rows_place row;
    uint8_t other_id[EDITORIAL_ID_BYTES] = {0x99u};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, posting_view_show_kit_open(&view_cells_bench));
    posting_view_show_kit_seed(SHOW_KIT_POSTED_ADDRESS);
    memcpy(pub_id, posting_view_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    view_cells_add_gone(other_id, 1u, 3u);
    view_cells_add_gone(pub_id, 2u, 3u);
    view_cells_mark_withdrawn(other_id, 1u);
    view_cells_mark_withdrawn(pub_id, 2u);
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "state", "posted");
    view_cells_check_place_state(test, 0u, "posted");
    posting_view_bench_pubs()->records[0].is_number_typed = 1u;
    posting_view_bench_pubs()->records[0].remote_id_bytes = 2u;
    memcpy(posting_view_bench_pubs()->remote_ids[0], "42", 2u);
    view_cells_add_gone(pub_id, 1u, 1u);
    view_cells_sheet(test);
    CHECK(test, strstr(view_cells_sheet_buf, "state: live, but a look did not find message ") != NULL);
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "state", "not_sure");
    view_cells_check_place_state(test, 0u, "not_sure");
}

static void t_view_cells_older_and_old_version(ctest_t *test) {
    rows_place row;
    publications_record *change;
    CHECK(test, posting_view_show_kit_open(&view_cells_bench));
    posting_view_show_kit_seed(SHOW_KIT_POSTED_ADDRESS);
    posting_view_bench_posts()->entries[0].revision = 2u;
    posting_view_bench_content()->posts[0].revision = 2u;
    posting_view_bench_pubs()->records[0].state = EDITORIAL_PUB_UNKNOWN_STATE;
    posting_view_bench_pubs()->records[1] = posting_view_bench_pubs()->records[0];
    posting_view_bench_pubs()->records[1].revision = 2u;
    posting_view_bench_pubs()->records[1].state = EDITORIAL_PUB_LIVE_STATE;
    (void)publications_key(posting_view_bench_posts()->entries[0].post_id, 2u, 1u,
                           posting_view_bench_pubs()->records[1].pub_id);
    (void)posting_pub_index_insert(posting_view_bench_pubs()->index,
                                   posting_view_bench_pubs()->records[1].pub_id, 1u);
    posting_view_bench_pubs()->count = 2u;
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "state", "posted");
    view_cells_check_place_state(test, 0u, "not_sure");
    view_cells_check_place_state(test, 1u, "posted");
    change = &posting_view_bench_pubs()->records[1];
    change->state = EDITORIAL_PUB_FAILED_STATE;
    change->due_utc = 0;
    change->actor = EDITORIAL_PUB_ACTOR_PERSON;
    posting_view_bench_content()->pubs[0].state = EDITORIAL_PUB_LIVE_STATE;
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "state", "not_sent");
}

static void t_view_cells_withdrawn_rejected_and_stopped_place(ctest_t *test) {
    rows_place row;
    CHECK(test, posting_view_show_kit_open(&view_cells_bench));
    posting_view_show_kit_seed(SHOW_KIT_WITHDRAWN_ONLINE);
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "state", "taken_back");
    view_cells_check_place_state(test, 0u, "posted");
    posting_view_show_kit_again(&view_cells_bench);
    posting_view_show_kit_seed(SHOW_KIT_REJECTED);
    posting_view_bench_pubs()->count = 1u;
    posting_view_bench_pubs()->records[0] = (publications_record){
        .channel = 1u, .revision = 1u, .state = EDITORIAL_PUB_LIVE_STATE, .mode = EDITORIAL_MODE_API};
    memcpy(posting_view_bench_pubs()->records[0].post_id, posting_view_bench_posts()->entries[0].post_id, EDITORIAL_ID_BYTES);
    (void)publications_key(posting_view_bench_pubs()->records[0].post_id, 1u, 1u, posting_view_bench_pubs()->records[0].pub_id);
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "state", "taken_back");
    view_cells_check_place_state(test, 0u, "posted");
    posting_view_show_kit_again(&view_cells_bench);
    posting_view_show_kit_seed(SHOW_KIT_CHANNEL_STOPPED);
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_check_place_state(test, 0u, "stopped");
}

static void t_view_cells_stop_no_pub_and_test_account(ctest_t *test) {
    rows_place row;
    posting_alert_record *rec;
    CHECK(test, posting_view_show_kit_open(&view_cells_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "channel_state", "on");
    rec = &posting_view_bench_alerts()->records[0];
    *rec = (posting_alert_record){.active = 1u, .kind = POSTING_ALERT_CHANNEL_HALTED, .channel = 1u, .http_status = 500u};
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "channel_state", "stopped");
    posting_view_show_kit_again(&view_cells_bench);
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    posting_stops_pause(&posting_view_bench_alerts()->stops, 1u, POSTING_VIEW_BENCH_BASE_US, 900u);
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "channel_state", "stopped");
    posting_view_show_kit_again(&view_cells_bench);
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    CHECK(test, posting_route_take_account(&posting_view_bench_content()->places, 1u, EDITORIAL_ACCOUNT_TEST));
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "test", "1");
    view_cells_expect(test, row, "channel_state", "on");
}

static void t_view_cells_price_note_and_waiting_reasons(ctest_t *test) {
    rows_place row;
    core_arena_t arena;
    view_said_row_info info;
    CHECK(test, posting_view_show_kit_open(&view_cells_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    memcpy(posting_view_bench_posts()->texts[0], "Entry 15 EUR", 12u);
    posting_view_bench_posts()->entries[0].text_bytes = 12u;
    CHECK(test, view_said_oracle_render(&view_cells_bench, &arena, &info));
    CHECK(test, view_said_oracle_has_note(&info, "price",
                                          "price: the text names an amount, the calendar has no prices"));
    posting_view_show_kit_again(&view_cells_bench);
    posting_view_show_kit_seed(SHOW_KIT_FOUR_PICTURES_ONE_BAD);
    CHECK(test, view_cells_open_waiting(test, &row));
    view_cells_expect(test, row, "can_approve", "0");
    view_cells_expect(test, row, "needs",
                      "a picture has no address under the picture base, so the post would go out without it."
                      " Change the pictures with edit, then approve, then schedule.");
    view_cells_expect(test, row, "step", "Change the pictures with edit, then approve, then schedule.");
}

static void view_cells_fill_instances(void) {
    view_cells_instances[0] = (ev_instance){
        .module = &posting_ask_module, .state = &view_cells_ask_state, .state_bytes = sizeof view_cells_ask_state};
    view_cells_instances[1] = (ev_instance){
        .module = &view_cells_mod_posts, .state = posting_view_bench_posts(), .state_bytes = sizeof(posts_state)};
    view_cells_instances[2] = (ev_instance){
        .module = &view_cells_mod_pubs, .state = posting_view_bench_pubs(), .state_bytes = sizeof(publications_book)};
    view_cells_instances[3] = (ev_instance){
        .module = &view_cells_mod_draft, .state = posting_view_bench_drafting(), .state_bytes = sizeof(drafting_state)};
    view_cells_instances[4] = (ev_instance){
        .module = &view_cells_mod_rules, .state = posting_view_bench_rules(), .state_bytes = sizeof(rules_state)};
    view_cells_instances[5] = (ev_instance){
        .module = &view_cells_mod_sched, .state = &view_cells_schedule, .state_bytes = sizeof(schedule_state)};
    view_cells_instances[6] = (ev_instance){
        .module = &view_cells_mod_week, .state = posting_view_bench_week_batch(), .state_bytes = sizeof(week_batch_state)};
    view_cells_instances[7] = (ev_instance){
        .module = &view_cells_mod_follow, .state = posting_view_bench_follow(), .state_bytes = sizeof(pub_follow_state)};
    view_cells_instances[8] = (ev_instance){
        .module = &view_cells_mod_marks, .state = posting_view_bench_marks(), .state_bytes = sizeof(pub_marks_state)};
    view_cells_instances[9] = (ev_instance){
        .module = &view_cells_mod_alerts, .state = posting_view_bench_alerts(),
        .state_bytes = sizeof(posting_alerts_state)};
    view_cells_instances[10] = (ev_instance){
        .module = &view_cells_mod_content, .state = posting_view_bench_content(),
        .state_bytes = sizeof(posting_content_state)};
    view_cells_shared[0] = view_cells_instances[10];
}

static bool view_cells_open_ask(ctest_t *test) {
    evwire_report report;
    static ev_subsystem sub;
    evtest_config cfg;
    evtest_kit_config extra;
    memset(&view_cells_ask_state, 0, sizeof view_cells_ask_state);
    schedule_init(&view_cells_schedule);
    view_cells_fill_instances();
    sub = (ev_subsystem){.name = "editorial", .catalog = &editorial_catalog,
                         .instances = view_cells_instances, .instance_count = 10u};
    cfg = (evtest_config){.system_name = "posting", .subsystem = &sub, .shared = view_cells_shared, .shared_count = 1u,
                          .foreign = &posting_foreign, .module = "editorial.posting_ask", .area = view_cells_area,
                          .area_bytes = sizeof view_cells_area, .scratch = view_cells_room,
                          .scratch_bytes = sizeof view_cells_room, .system_number = 1u};
    extra = (evtest_kit_config){.journal = view_cells_journal, .journal_bytes = sizeof view_cells_journal,
                                .step_bytes = 131072u, .inputs = view_cells_inputs, .input_count = 1u};
    CHECK_EQ_I64(test, evtest_kit_open(&view_cells_ask_kit, &cfg, &extra, &report), EVTEST_OK);
    view_cells_ask_state.access.editors[0] = (posting_ask_editor){.person = 9u, .role = 1u, .used = 1u};
    view_cells_ask_state.access.editor_count = 1u;
    view_cells_ask_state.access.approvers[0] = (posting_ask_approver){.person = 9u, .enabled = 1u, .used = 1u};
    view_cells_ask_state.access.approver_count = 1u;
    return true;
}

static bool view_cells_approve(core_str_t hash, editorial_posting_answered *answer) {
    char id_hex[33];
    call_request req = {.ticket = {.conn = 1u, .person = 9u, .tool = POSTING_TOOL_APPROVE, .caller = 1u},
                        .starts = 100u, .args_bytes = 128u, .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    evtest_event event = {.kind = EDITORIAL_CALL_ASKED, .payload = view_cells_req_buf,
                          .len = (uint32_t)sizeof req + 128u,
                          .time_us = (int64_t)POSTING_VIEW_SHOW_KIT_NOW * 1000000};
    posting_view_bench_hex(posting_view_bench_posts()->entries[0].post_id, EDITORIAL_ID_BYTES, id_hex);
    id_hex[32] = '\0';
    memcpy(view_cells_args, "{\"post_id\":\"", 12u);
    memcpy(view_cells_args + 12u, id_hex, 32u);
    memcpy(view_cells_args + 44u, "\",\"content_hash\":\"", 18u);
    memcpy(view_cells_args + 62u, hash.ptr, 64u);
    memcpy(view_cells_args + 126u, "\"}", 3u);
    memcpy(view_cells_req_buf, &req, sizeof req);
    memcpy(view_cells_req_buf + sizeof req, view_cells_args, 128u);
    if (evtest_kit_step(&view_cells_ask_kit, &event) != EVTEST_OK) return false;
    for (uint32_t idx = 0u; idx < evtest_output_count(&view_cells_ask_kit.bench); idx++) {
        ev_head head;
        const unsigned char *bytes = NULL;
        if (!evtest_output(&view_cells_ask_kit.bench, idx, &head, &bytes)) continue;
        if (head.kind == EDITORIAL_POSTING_ANSWERED && head.len >= sizeof *answer) {
            memcpy(answer, bytes, sizeof *answer);
            return true;
        }
    }
    return false;
}

static void view_cells_check_state_14_one(ctest_t *test, uint8_t lost_why, bool want_ok) {
    rows_place row;
    editorial_posting_answered answer;
    posting_view_show_kit_again(&view_cells_bench);
    posting_view_show_kit_seed(SHOW_KIT_APPROVED_PLANNED);
    posting_view_bench_pubs()->count = 0u;
    posting_view_bench_content()->pubs[0].used = 0u;
    posting_view_bench_content()->posts[0].state = EDITORIAL_POST_STALE_STATE;
    posting_view_bench_content()->posts[0].lost_why = lost_why;
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_STALE_STATE;
    view_said_kit_apply(VIEW_SAID_CHANGE_LOST_PLAN);
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "unread", "0");
    view_cells_expect(test, row, "state", "needs_a_new_yes");
    view_cells_expect(test, row, "can_approve", want_ok ? "1" : "0");
    CHECK(test, view_cells_approve(view_cells_cell(row, "hash"), &answer));
    if (want_ok) CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_OK);
    else CHECK(test, answer.outcome != POSTING_OUTCOME_OK);
}

static void t_view_cells_cut_prices_stay_and_block(ctest_t *test) {
    static const char name[] = "Early bird, a drink";
    rows_place row;
    core_str_t prices;
    drafting_event *own = &posting_view_bench_drafting()->events[0];
    CHECK(test, posting_view_show_kit_open(&view_cells_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    posting_view_bench_id(own->event_id, 0x20u, POSTING_VIEW_SHOW_KIT_EVENT);
    own->used = 1u;
    own->has_tickets = 1u;
    own->tickets_count = 16u;
    for (uint32_t slot = 0u; slot < 16u; slot++) {
        own->tickets[slot] = (calendar_ticket_row){.price = 1000, .en_len = 19u};
        memcpy(own->tickets[slot].name_en, name, 19u);
    }
    CHECK(test, view_cells_open_show(test, &row));
    prices = view_cells_cell(row, "prices");
    CHECK_EQ_U64(test, prices.len, 234u);
    CHECK(test, prices.len == 234u && memcmp(prices.ptr + 222u, "; and 9 more", 12u) == 0);
    view_cells_expect(test, row, "unread", "32");
    view_cells_expect(test, row, "can_approve", "0");
}

static void t_view_cells_state_14_approve_again(ctest_t *test) {
    CHECK(test, posting_view_show_kit_open(&view_cells_bench));
    CHECK(test, view_cells_open_ask(test));
    view_cells_check_state_14_one(test, POSTING_APPROVAL_SETUP_CHANGED, true);
    view_cells_check_state_14_one(test, POSTING_APPROVAL_NO_ROUTE, true);
    view_cells_check_state_14_one(test, POSTING_APPROVAL_OLD_CAME, true);
    view_cells_check_state_14_one(test, POSTING_APPROVAL_EVENT_MOVED, false);
}

static void t_view_cells_missing_parents(ctest_t *test) {
    rows_place row;
    CHECK(test, posting_view_show_kit_open(&view_cells_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    posting_view_bench_content()->events[0].used = 0u;
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "unread", "60");
    posting_view_show_kit_again(&view_cells_bench);
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    memset(&posting_view_bench_content()->channels[0], 0, sizeof(posting_content_channel));
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "channel_state", NULL);
    posting_view_show_kit_again(&view_cells_bench);
    posting_view_show_kit_seed(SHOW_KIT_POSTED_ADDRESS);
    posting_view_bench_pubs()->count = 0u;
    CHECK(test, view_cells_open_show(test, &row));
    view_cells_expect(test, row, "state", "planned");
}

CTEST_SUITE("posting_view_cells",
            {"gone_and_withdrawn_states", t_view_cells_gone_and_withdrawn_states},
            {"typed_unseen_and_mark_mismatch", t_view_cells_typed_unseen_and_mark_mismatch},
            {"older_and_old_version", t_view_cells_older_and_old_version},
            {"withdrawn_rejected_and_stopped_place", t_view_cells_withdrawn_rejected_and_stopped_place},
            {"stop_no_pub_and_test_account", t_view_cells_stop_no_pub_and_test_account},
            {"price_note_and_waiting_reasons", t_view_cells_price_note_and_waiting_reasons},
            {"cut_prices_stay_and_block", t_view_cells_cut_prices_stay_and_block},
            {"state_14_approve_again", t_view_cells_state_14_approve_again},
            {"missing_parents", t_view_cells_missing_parents})
