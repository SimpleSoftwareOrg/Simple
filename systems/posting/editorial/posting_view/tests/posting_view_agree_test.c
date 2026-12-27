#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_oracle.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"
#include "systems/posting/foreign/posting_foreign.h"

static posting_view_bench view_agree_bench;
static posting_view_scratch view_agree_scratch;
static posting_parts view_agree_parts;
static core_arena_t view_agree_arena;
static view_said_row_info view_agree_info;
static char view_agree_sheet[POSTING_VIEW_SHOW_MAX];
static posting_ask_state view_agree_ask_state;
static schedule_state view_agree_schedule;
static evtest_kit view_agree_ask_kit;
static _Alignas(16) unsigned char view_agree_area[262144];
static _Alignas(16) unsigned char view_agree_journal[262144];
static _Alignas(16) unsigned char view_agree_room[sizeof(posting_ask_scratch) * 2u];
static _Alignas(8) unsigned char view_agree_req_buf[CALL_REQUEST_BYTES + 256u];
static char view_agree_args[160];

static const ev_selector view_agree_sel_posts[] = {{.name = "editorial.posts", .bytes = sizeof(posts_state)}};
static const ev_selector view_agree_sel_pubs[] = {{.name = "editorial.publications", .bytes = sizeof(publications_book)}};
static const ev_selector view_agree_sel_draft[] = {{.name = "editorial.drafting", .bytes = sizeof(drafting_state)}};
static const ev_selector view_agree_sel_rules[] = {{.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_selector view_agree_sel_content[] = {{.name = "posting.content", .bytes = sizeof(posting_content_state)}};
static const ev_selector view_agree_sel_sched[] = {{.name = "editorial.schedule", .bytes = sizeof(schedule_state)}};
static const ev_selector view_agree_sel_week[] = {{.name = "editorial.week_batch", .bytes = sizeof(week_batch_state)}};
static const ev_selector view_agree_sel_follow[] = {{.name = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)}};
static const ev_selector view_agree_sel_marks[] = {{.name = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)}};
static const ev_selector view_agree_sel_alerts[] = {{.name = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)}};

static const ev_module view_agree_mod_posts = {
    .name = "editorial.posts", .selectors = view_agree_sel_posts, .selector_count = 1u,
    .state_bytes = sizeof(posts_state)};
static const ev_module view_agree_mod_pubs = {
    .name = "editorial.publications", .selectors = view_agree_sel_pubs, .selector_count = 1u,
    .state_bytes = sizeof(publications_book)};
static const ev_module view_agree_mod_draft = {
    .name = "editorial.drafting", .selectors = view_agree_sel_draft, .selector_count = 1u,
    .state_bytes = sizeof(drafting_state)};
static const ev_module view_agree_mod_rules = {
    .name = "editorial.rules", .selectors = view_agree_sel_rules, .selector_count = 1u,
    .state_bytes = sizeof(rules_state)};
static const ev_module view_agree_mod_content = {
    .name = "posting.content", .selectors = view_agree_sel_content, .selector_count = 1u,
    .state_bytes = sizeof(posting_content_state)};
static const ev_module view_agree_mod_sched = {
    .name = "editorial.schedule", .selectors = view_agree_sel_sched, .selector_count = 1u,
    .state_bytes = sizeof(schedule_state)};
static const ev_module view_agree_mod_week = {
    .name = "editorial.week_batch", .selectors = view_agree_sel_week, .selector_count = 1u,
    .state_bytes = sizeof(week_batch_state)};
static const ev_module view_agree_mod_follow = {
    .name = "editorial.pub_follow", .selectors = view_agree_sel_follow, .selector_count = 1u,
    .state_bytes = sizeof(pub_follow_state)};
static const ev_module view_agree_mod_marks = {
    .name = "editorial.pub_marks", .selectors = view_agree_sel_marks, .selector_count = 1u,
    .state_bytes = sizeof(pub_marks_state)};
static const ev_module view_agree_mod_alerts = {
    .name = "editorial.posting_alerts", .selectors = view_agree_sel_alerts, .selector_count = 1u,
    .state_bytes = sizeof(posting_alerts_state)};

static const ev_kind_ref view_agree_inputs[] = {{EDITORIAL_CALL_ASKED, &call_asked_entry}};
static ev_instance view_agree_instances[11];
static ev_instance view_agree_shared[1];

typedef struct view_agree_word_pair {
    const char *text_prefix;
    const char *cell_state;
} view_agree_word_pair;

static const view_agree_word_pair view_agree_table[] = {
    {"gone, the message is no longer on the channel", "gone"},
    {"gone, the service no longer has the post", "gone"},
    {"live, but a look did not find message ", "not_sure"},
    {"live with the old version, the change did not arrive", "not_sent"},
    {"withdrawn", "taken_back"},
    {"rejected", "taken_back"},
    {"waiting, the channel is stopped", "stopped"},
    {"waits, the channel asked for a pause", "stopped"},
    {"waits, the bot takes no call", "stopped"},
    {"waits, the channel is disabled", "switched_off"},
    {"waits, the channel is switched off", "stopped"},
    {"missed", "too_late"},
    {"due", "planned"},
    {"in_flight", "being_sent"},
    {"live", "posted"},
    {"failed", "not_sent"},
    {"unknown", "not_sure"},
    {"scheduled", "planned"},
    {"approved", "no_time_yet"},
};

static bool view_agree_starts(core_str_t text, const char *prefix) {
    size_t need = strlen(prefix);
    return text.len >= need && memcmp(text.ptr, prefix, need) == 0;
}

static bool view_agree_in_list(core_str_t cell, const char *const *allowed, size_t count) {
    for (size_t idx = 0u; idx < count; idx++) {
        if (core_str_eq(cell, core_str_from_cstr(allowed[idx]))) return true;
    }
    return false;
}

static bool view_agree_state_ok(core_str_t text_word, core_str_t cell_state) {
    static const char *const draft_ok[] = {"needs_a_yes", "no_address", "no_text", "needs_a_new_yes", "has_begun"};
    static const char *const stale_ok[] = {"text_is_old", "out_of_date", "has_begun", "needs_a_new_yes"};
    static const char *const sched_ok[] = {"planned", "waits", "no_address", "quiet_day", "too_late", "has_begun"};
    size_t total = sizeof view_agree_table / sizeof view_agree_table[0];
    if (view_agree_starts(text_word, "draft")) return view_agree_in_list(cell_state, draft_ok, 5u);
    if (view_agree_starts(text_word, "stale")) return view_agree_in_list(cell_state, stale_ok, 4u);
    if (view_agree_starts(text_word, "scheduled")) return view_agree_in_list(cell_state, sched_ok, 6u);
    for (size_t idx = 0u; idx < total; idx++) {
        if (view_agree_starts(text_word, view_agree_table[idx].text_prefix)) {
            return core_str_eq(cell_state, core_str_from_cstr(view_agree_table[idx].cell_state));
        }
    }
    return false;
}

static void view_agree_fill_instances(void) {
    view_agree_instances[0] = (ev_instance){
        .module = &posting_ask_module, .state = &view_agree_ask_state, .state_bytes = sizeof view_agree_ask_state};
    view_agree_instances[1] = (ev_instance){
        .module = &view_agree_mod_posts, .state = posting_view_bench_posts(), .state_bytes = sizeof(posts_state)};
    view_agree_instances[2] = (ev_instance){
        .module = &view_agree_mod_pubs, .state = posting_view_bench_pubs(), .state_bytes = sizeof(publications_book)};
    view_agree_instances[3] = (ev_instance){
        .module = &view_agree_mod_draft, .state = posting_view_bench_drafting(), .state_bytes = sizeof(drafting_state)};
    view_agree_instances[4] = (ev_instance){
        .module = &view_agree_mod_rules, .state = posting_view_bench_rules(), .state_bytes = sizeof(rules_state)};
    view_agree_instances[5] = (ev_instance){
        .module = &view_agree_mod_sched, .state = &view_agree_schedule, .state_bytes = sizeof(schedule_state)};
    view_agree_instances[6] = (ev_instance){
        .module = &view_agree_mod_week, .state = posting_view_bench_week_batch(), .state_bytes = sizeof(week_batch_state)};
    view_agree_instances[7] = (ev_instance){
        .module = &view_agree_mod_follow, .state = posting_view_bench_follow(), .state_bytes = sizeof(pub_follow_state)};
    view_agree_instances[8] = (ev_instance){
        .module = &view_agree_mod_marks, .state = posting_view_bench_marks(), .state_bytes = sizeof(pub_marks_state)};
    view_agree_instances[9] = (ev_instance){
        .module = &view_agree_mod_alerts, .state = posting_view_bench_alerts(),
        .state_bytes = sizeof(posting_alerts_state)};
    view_agree_instances[10] = (ev_instance){
        .module = &view_agree_mod_content, .state = posting_view_bench_content(),
        .state_bytes = sizeof(posting_content_state)};
    view_agree_shared[0] = view_agree_instances[10];
}

static bool view_agree_open_all(ctest_t *test) {
    evwire_report report;
    static ev_subsystem sub;
    evtest_config cfg;
    evtest_kit_config extra;
    CHECK(test, posting_view_show_kit_open(&view_agree_bench));
    memset(&view_agree_ask_state, 0, sizeof view_agree_ask_state);
    schedule_init(&view_agree_schedule);
    view_agree_fill_instances();
    sub = (ev_subsystem){.name = "editorial", .catalog = &editorial_catalog,
                         .instances = view_agree_instances, .instance_count = 10u};
    cfg = (evtest_config){.system_name = "posting", .subsystem = &sub, .shared = view_agree_shared, .shared_count = 1u,
                          .foreign = &posting_foreign, .module = "editorial.posting_ask", .area = view_agree_area,
                          .area_bytes = sizeof view_agree_area, .scratch = view_agree_room,
                          .scratch_bytes = sizeof view_agree_room, .system_number = 1u};
    extra = (evtest_kit_config){.journal = view_agree_journal, .journal_bytes = sizeof view_agree_journal,
                                .step_bytes = 131072u, .inputs = view_agree_inputs, .input_count = 1u};
    CHECK_EQ_I64(test, evtest_kit_open(&view_agree_ask_kit, &cfg, &extra, &report), EVTEST_OK);
    view_agree_ask_state.access.editors[0] = (posting_ask_editor){.person = 9u, .role = 1u, .used = 1u};
    view_agree_ask_state.access.editor_count = 1u;
    view_agree_ask_state.access.approvers[0] = (posting_ask_approver){.person = 9u, .enabled = 1u, .used = 1u};
    view_agree_ask_state.access.approver_count = 1u;
    return true;
}

static bool view_agree_call_approve(core_str_t hash, editorial_posting_answered *answer) {
    char id_hex[33];
    call_request req = {.ticket = {.conn = 1u, .person = 9u, .tool = POSTING_TOOL_APPROVE, .caller = 1u},
                        .starts = 100u, .args_bytes = 128u, .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    evtest_event event = {.kind = EDITORIAL_CALL_ASKED, .payload = view_agree_req_buf,
                          .len = (uint32_t)sizeof req + 128u,
                          .time_us = (int64_t)POSTING_VIEW_SHOW_KIT_NOW * 1000000};
    if (hash.len != 64u) return false;
    posting_view_bench_hex(posting_view_bench_posts()->entries[0].post_id, EDITORIAL_ID_BYTES, id_hex);
    id_hex[32] = '\0';
    memcpy(view_agree_args, "{\"post_id\":\"", 12u);
    memcpy(view_agree_args + 12u, id_hex, 32u);
    memcpy(view_agree_args + 44u, "\",\"content_hash\":\"", 18u);
    memcpy(view_agree_args + 62u, hash.ptr, 64u);
    memcpy(view_agree_args + 126u, "\"}", 3u);
    memcpy(view_agree_req_buf, &req, sizeof req);
    memcpy(view_agree_req_buf + sizeof req, view_agree_args, 128u);
    if (evtest_kit_step(&view_agree_ask_kit, &event) != EVTEST_OK) return false;
    for (uint32_t idx = 0u; idx < evtest_output_count(&view_agree_ask_kit.bench); idx++) {
        ev_head head;
        const unsigned char *bytes = NULL;
        if (!evtest_output(&view_agree_ask_kit.bench, idx, &head, &bytes)) continue;
        if (head.kind == EDITORIAL_POSTING_ANSWERED && head.len >= sizeof *answer) {
            memcpy(answer, bytes, sizeof *answer);
            return true;
        }
    }
    return false;
}

static bool view_agree_not_found(size_t place) {
    const pub_marks_state *marks = posting_view_bench_marks();
    const publications_channel_view *item = &view_agree_scratch.pub_views[place];
    for (uint32_t idx = 0u; idx < marks->count; idx++) {
        const pub_marks_record *mark = &marks->records[idx];
        if (mark->channel == item->channel && memcmp(mark->pub_id, item->pub_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

static const char *view_agree_wait_cell(size_t place) {
    const uint8_t reason = posting_view_bench_pubs()->records[place].reason;
    if (reason == EDITORIAL_WAIT_MANUAL) return "by_hand";
    return reason == EDITORIAL_WAIT_UNKNOWN || reason == 0u ? "not_sure" : "needs_help";
}

static bool view_agree_place_ok(size_t place, core_str_t word, core_str_t cell) {
    bool typed = posting_view_bench_pubs()->records[place].is_number_typed != 0u;
    if (view_agree_starts(word, "waits_person")) return core_str_eq(cell, core_str_from_cstr(view_agree_wait_cell(place)));
    if (!view_agree_starts(word, "live ") || !view_agree_not_found(place)) return view_agree_state_ok(word, cell);
    return core_str_eq(cell, core_str_from_cstr(typed ? "not_sure" : "gone"));
}

static bool view_agree_post_ok(core_str_t word, core_str_t cell) {
    if (!view_agree_starts(word, "waits_person")) return view_agree_state_ok(word, cell);
    for (size_t place = 0u; place < posting_view_bench_pubs()->count; place++) {
        if (core_str_eq(cell, core_str_from_cstr(view_agree_wait_cell(place)))) return true;
    }
    return false;
}

static void view_agree_check_places(ctest_t *test, const view_said_row_info *info) {
    size_t count = json_len(info->places);
    size_t offset = 0u;
    const char *limit = strstr(view_agree_sheet, "\ntext:");
    const char *pubs_at = strstr(view_agree_sheet, "\npublications:\n");
    if (pubs_at == NULL) return;
    offset = (size_t)(pubs_at - view_agree_sheet);
    for (size_t idx = 0u; idx < count; idx++) {
        const char *found = strstr(view_agree_sheet + offset, " state=");
        core_str_t state_cell = {NULL, 0u};
        if (found == NULL || (limit != NULL && found > limit)) return;
        CHECK(test, json_get_str(json_obj_get(json_at(info->places, idx), core_str_from_cstr("state")), &state_cell));
        CHECK(test, view_agree_place_ok(idx, (core_str_t){found + 7u, strlen(found + 7u)}, state_cell));
        offset = (size_t)(found + 7u - view_agree_sheet);
    }
}

static void view_agree_check_approve(ctest_t *test, const view_said_row_info *info) {
    core_str_t hash = view_said_oracle_cell(info, "hash");
    core_str_t step = view_said_oracle_cell(info, "step");
    core_str_t needs = view_said_oracle_cell(info, "needs");
    editorial_posting_answered approve_ans;
    if (hash.len != 64u || info->unread != 0u) return;
    CHECK(test, view_agree_call_approve(hash, &approve_ans));
    if (info->can_approve == 1u) CHECK_EQ_U64(test, approve_ans.outcome, POSTING_OUTCOME_OK);
    else if (approve_ans.outcome == POSTING_OUTCOME_OK) CHECK(test, step.len > 0u || needs.len > 0u);
}

static void view_agree_check_one(ctest_t *test) {
    posting_view_facts facts = {
        .posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
        .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
        .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
        .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
        .week_batch = posting_view_bench_week_batch(), .schedule = &view_agree_schedule,
        .now_utc = POSTING_VIEW_SHOW_KIT_NOW};
    posting_view_buf sheet = {.data = view_agree_sheet, .cap = sizeof view_agree_sheet - 1u, .parts = &view_agree_parts};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    view_agree_parts = (posting_parts){0};
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    CHECK(test, posting_view_show_sheet(&facts, &view_agree_scratch, post_id, &sheet));
    view_agree_sheet[sheet.used] = '\0';
    CHECK(test, view_said_oracle_render(&view_agree_bench, &view_agree_arena, &view_agree_info));
    CHECK(test, view_agree_post_ok(posting_view_buf_part_of(&sheet, POSTING_PART_STATE), view_said_oracle_cell(&view_agree_info, "state")));
    view_agree_check_places(test, &view_agree_info);
    view_agree_check_approve(test, &view_agree_info);
}

static void view_agree_run_slice(ctest_t *test, posting_view_show_kit_case which, uint32_t turn, uint32_t want) {
    uint32_t runs = 0u;
    uint32_t pair = 0u;
    CHECK(test, view_agree_open_all(test));
    for (uint32_t first = 0u; first < VIEW_SAID_CHANGE_COUNT; first++) {
        for (uint32_t second = first + 1u; second < VIEW_SAID_CHANGE_COUNT; second++) {
            pair += 1u;
            if (pair % 12u != turn) continue;
            posting_view_show_kit_again(&view_agree_bench);
            posting_view_show_kit_seed(which);
            view_said_kit_apply(first);
            view_said_kit_apply(second);
            view_agree_check_one(test);
            runs += 1u;
        }
    }
    CHECK_EQ_U64(test, runs, want);
}

static void t_view_agree_draft_pairs_one(ctest_t *test) {
    view_agree_run_slice(test, SHOW_KIT_DRAFT_READY, 0u, 49u);
}

static void t_view_agree_draft_pairs_two(ctest_t *test) {
    view_agree_run_slice(test, SHOW_KIT_DRAFT_READY, 6u, 50u);
}

static void t_view_agree_change_pairs_one(ctest_t *test) {
    view_agree_run_slice(test, SHOW_KIT_CHANGE_CAN_EDIT, 1u, 50u);
}

static void t_view_agree_change_pairs_two(ctest_t *test) {
    view_agree_run_slice(test, SHOW_KIT_CHANGE_CAN_EDIT, 7u, 50u);
}

static void t_view_agree_posted_pairs_one(ctest_t *test) {
    view_agree_run_slice(test, SHOW_KIT_POSTED_ADDRESS, 2u, 50u);
}

static void t_view_agree_posted_pairs_two(ctest_t *test) {
    view_agree_run_slice(test, SHOW_KIT_POSTED_ADDRESS, 8u, 49u);
}

static void t_view_agree_withdrawn_pairs_one(ctest_t *test) {
    view_agree_run_slice(test, SHOW_KIT_WITHDRAWN_ONLINE, 3u, 50u);
}

static void t_view_agree_withdrawn_pairs_two(ctest_t *test) {
    view_agree_run_slice(test, SHOW_KIT_WITHDRAWN_ONLINE, 9u, 49u);
}

static void t_view_agree_scheduled_pairs_one(ctest_t *test) {
    view_agree_run_slice(test, SHOW_KIT_APPROVED_PLANNED, 4u, 50u);
}

static void t_view_agree_scheduled_pairs_two(ctest_t *test) {
    view_agree_run_slice(test, SHOW_KIT_APPROVED_PLANNED, 10u, 49u);
}

CTEST_SUITE("posting_view_agree",
            {"draft_pairs_one", t_view_agree_draft_pairs_one},
            {"draft_pairs_two", t_view_agree_draft_pairs_two},
            {"change_pairs_one", t_view_agree_change_pairs_one},
            {"change_pairs_two", t_view_agree_change_pairs_two},
            {"posted_pairs_one", t_view_agree_posted_pairs_one},
            {"posted_pairs_two", t_view_agree_posted_pairs_two},
            {"withdrawn_pairs_one", t_view_agree_withdrawn_pairs_one},
            {"withdrawn_pairs_two", t_view_agree_withdrawn_pairs_two},
            {"scheduled_pairs_one", t_view_agree_scheduled_pairs_one},
            {"scheduled_pairs_two", t_view_agree_scheduled_pairs_two})
