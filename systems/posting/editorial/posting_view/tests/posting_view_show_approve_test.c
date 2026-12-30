#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/narrow.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"
#include "systems/posting/foreign/posting_foreign.h"

static posting_view_bench show_ask_bench;
static posting_view_scratch show_ask_scratch;
static posting_parts show_ask_spans;
static posting_ask_state show_ask_state;
static schedule_state show_ask_schedule;
static evtest_kit show_ask_kit;
static _Alignas(16) unsigned char show_ask_area[262144];
static _Alignas(16) unsigned char show_ask_journal[262144];
static _Alignas(16) unsigned char show_ask_room[sizeof(posting_ask_scratch) * 2u];
static _Alignas(8) unsigned char show_ask_req_buf[CALL_REQUEST_BYTES + 256u];
static char show_ask_sheet[POSTING_VIEW_SHOW_MAX];
static char show_ask_args[160];

static const ev_selector show_ask_posts_sel[] = {{.name = "editorial.posts", .bytes = sizeof(posts_state)}};
static const ev_selector show_ask_pubs_sel[] = {{.name = "editorial.publications", .bytes = sizeof(publications_book)}};
static const ev_selector show_ask_draft_sel[] = {{.name = "editorial.drafting", .bytes = sizeof(drafting_state)}};
static const ev_selector show_ask_rules_sel[] = {{.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_selector show_ask_content_sel[] = {{.name = "posting.content", .bytes = sizeof(posting_content_state)}};
static const ev_selector show_ask_sched_sel[] = {{.name = "editorial.schedule", .bytes = sizeof(schedule_state)}};
static const ev_selector show_ask_week_sel[] = {{.name = "editorial.week_batch", .bytes = sizeof(week_batch_state)}};
static const ev_selector show_ask_follow_sel[] = {{.name = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)}};
static const ev_selector show_ask_marks_sel[] = {{.name = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)}};
static const ev_selector show_ask_alerts_sel[] = {{.name = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)}};

static const ev_module show_ask_posts_mod = {
    .name = "editorial.posts", .selectors = show_ask_posts_sel, .selector_count = 1u, .state_bytes = sizeof(posts_state)};
static const ev_module show_ask_pubs_mod = {
    .name = "editorial.publications", .selectors = show_ask_pubs_sel, .selector_count = 1u, .state_bytes = sizeof(publications_book)};
static const ev_module show_ask_draft_mod = {
    .name = "editorial.drafting", .selectors = show_ask_draft_sel, .selector_count = 1u, .state_bytes = sizeof(drafting_state)};
static const ev_module show_ask_rules_mod = {
    .name = "editorial.rules", .selectors = show_ask_rules_sel, .selector_count = 1u, .state_bytes = sizeof(rules_state)};
static const ev_module show_ask_content_mod = {
    .name = "posting.content", .selectors = show_ask_content_sel, .selector_count = 1u, .state_bytes = sizeof(posting_content_state)};
static const ev_module show_ask_sched_mod = {
    .name = "editorial.schedule", .selectors = show_ask_sched_sel, .selector_count = 1u, .state_bytes = sizeof(schedule_state)};
static const ev_module show_ask_week_mod = {
    .name = "editorial.week_batch", .selectors = show_ask_week_sel, .selector_count = 1u, .state_bytes = sizeof(week_batch_state)};
static const ev_module show_ask_follow_mod = {
    .name = "editorial.pub_follow", .selectors = show_ask_follow_sel, .selector_count = 1u, .state_bytes = sizeof(pub_follow_state)};
static const ev_module show_ask_marks_mod = {
    .name = "editorial.pub_marks", .selectors = show_ask_marks_sel, .selector_count = 1u, .state_bytes = sizeof(pub_marks_state)};
static const ev_module show_ask_alerts_mod = {
    .name = "editorial.posting_alerts", .selectors = show_ask_alerts_sel, .selector_count = 1u, .state_bytes = sizeof(posting_alerts_state)};

static const ev_kind_ref show_ask_inputs[] = {{EDITORIAL_CALL_ASKED, &call_asked_entry}};
static ev_instance show_ask_instances[11];
static ev_instance show_ask_shared[1];

static void show_ask_fill_instances(void) {
    show_ask_instances[0] = (ev_instance){.module = &posting_ask_module, .state = &show_ask_state, .state_bytes = sizeof show_ask_state};
    show_ask_instances[1] = (ev_instance){.module = &show_ask_posts_mod, .state = posting_view_bench_posts(), .state_bytes = sizeof(posts_state)};
    show_ask_instances[2] = (ev_instance){.module = &show_ask_pubs_mod, .state = posting_view_bench_pubs(), .state_bytes = sizeof(publications_book)};
    show_ask_instances[3] = (ev_instance){.module = &show_ask_draft_mod, .state = posting_view_bench_drafting(), .state_bytes = sizeof(drafting_state)};
    show_ask_instances[4] = (ev_instance){.module = &show_ask_rules_mod, .state = posting_view_bench_rules(), .state_bytes = sizeof(rules_state)};
    show_ask_instances[5] = (ev_instance){.module = &show_ask_sched_mod, .state = &show_ask_schedule, .state_bytes = sizeof(schedule_state)};
    show_ask_instances[6] = (ev_instance){.module = &show_ask_week_mod, .state = posting_view_bench_week_batch(), .state_bytes = sizeof(week_batch_state)};
    show_ask_instances[7] = (ev_instance){.module = &show_ask_follow_mod, .state = posting_view_bench_follow(), .state_bytes = sizeof(pub_follow_state)};
    show_ask_instances[8] = (ev_instance){.module = &show_ask_marks_mod, .state = posting_view_bench_marks(), .state_bytes = sizeof(pub_marks_state)};
    show_ask_instances[9] = (ev_instance){.module = &show_ask_alerts_mod, .state = posting_view_bench_alerts(), .state_bytes = sizeof(posting_alerts_state)};
    show_ask_instances[10] = (ev_instance){.module = &show_ask_content_mod,
                                           .state = posting_view_bench_content(),
                                           .state_bytes = sizeof(posting_content_state)};
    show_ask_shared[0] = show_ask_instances[10];
}

static bool show_ask_open(ctest_t *test) {
    evwire_report report;
    static ev_subsystem sub;
    evtest_config cfg;
    evtest_kit_config extra;
    evtest_rc open_rc;
    memset(&show_ask_state, 0, sizeof show_ask_state);
    schedule_init(&show_ask_schedule);
    show_ask_fill_instances();
    sub = (ev_subsystem){.name = "editorial", .catalog = &editorial_catalog, .instances = show_ask_instances, .instance_count = 10u};
    cfg = (evtest_config){.system_name = "posting", .subsystem = &sub, .shared = show_ask_shared, .shared_count = 1u,
                          .foreign = &posting_foreign, .module = "editorial.posting_ask", .area = show_ask_area,
                          .area_bytes = sizeof show_ask_area, .scratch = show_ask_room,
                          .scratch_bytes = sizeof show_ask_room, .system_number = 1u};
    extra = (evtest_kit_config){.journal = show_ask_journal, .journal_bytes = sizeof show_ask_journal,
                                .step_bytes = 131072u, .inputs = show_ask_inputs, .input_count = 1u};
    open_rc = evtest_kit_open(&show_ask_kit, &cfg, &extra, &report);
    CHECK_EQ_I64(test, open_rc, EVTEST_OK);
    if (open_rc != EVTEST_OK) return false;
    CHECK(test, posting_view_show_kit_open(&show_ask_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    return true;
}

static posting_view_facts show_ask_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(),
                                .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(),
                                .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(),
                                .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(),
                                .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(),
                                .schedule = &show_ask_schedule,
                                .now_utc = POSTING_VIEW_SHOW_KIT_NOW};
}

static void show_ask_format_args(const uint8_t post_id[EDITORIAL_ID_BYTES], core_str_t hash_part) {
    char id_hex[33];
    posting_view_bench_hex(post_id, EDITORIAL_ID_BYTES, id_hex);
    id_hex[32] = '\0';
    memcpy(show_ask_args, "{\"post_id\":\"", 12u);
    memcpy(show_ask_args + 12u, id_hex, 32u);
    memcpy(show_ask_args + 44u, "\",\"content_hash\":\"", 18u);
    memcpy(show_ask_args + 62u, hash_part.ptr, 64u);
    memcpy(show_ask_args + 126u, "\"}", 3u);
}

static bool show_ask_call_approve(editorial_posting_answered *answer) {
    size_t args_len = strlen(show_ask_args);
    uint32_t safe_len = 0u;
    uint32_t count;
    bool found = false;
    call_request req = {.ticket = {.conn = 1u, .person = 9u, .tool = POSTING_TOOL_APPROVE, .caller = 1u},
                        .starts = 100u,
                        .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    evtest_event event = {.kind = EDITORIAL_CALL_ASKED, .payload = show_ask_req_buf,
                          .time_us = (int64_t)POSTING_VIEW_SHOW_KIT_NOW * 1000000};
    if (!core_narrow_u32(args_len, &safe_len)) return false;
    req.args_bytes = safe_len;
    memcpy(show_ask_req_buf, &req, sizeof req);
    memcpy(show_ask_req_buf + sizeof req, show_ask_args, safe_len);
    event.len = (uint32_t)sizeof req + safe_len;
    if (evtest_kit_step(&show_ask_kit, &event) != EVTEST_OK) return false;
    count = evtest_output_count(&show_ask_kit.bench);
    for (uint32_t idx = 0u; idx < count; idx++) {
        ev_head head;
        const unsigned char *bytes = NULL;
        if (!evtest_output(&show_ask_kit.bench, idx, &head, &bytes)) continue;
        if (head.kind != EDITORIAL_POSTING_ANSWERED || head.len < sizeof *answer) continue;
        memcpy(answer, bytes, sizeof *answer);
        found = true;
    }
    return found;
}

static void show_ask_grant_approver(void) {
    show_ask_state.access.editors[0] = (posting_ask_editor){.person = 9u, .role = 1u, .used = 1u};
    show_ask_state.access.editor_count = 1u;
    show_ask_state.access.approvers[0] = (posting_ask_approver){.person = 9u, .enabled = 1u, .used = 1u};
    show_ask_state.access.approver_count = 1u;
}

static void show_ask_change_place(void) {
    posting_route_id *slot = &posting_view_bench_content()->places.channel_route_ids[0].items[0];
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_DRAFT;
    posting_view_bench_content()->posts[0].state = EDITORIAL_POST_DRAFT;
    posting_view_bench_content()->posts[0].has_approval = 0u;
    slot->len = 14u;
    memcpy(slot->value, "-1009999999999", 14u);
}

static void t_show_approve_hash_accepted_then_place_changed(ctest_t *test) {
    static posting_view_facts facts;
    posting_view_buf buf = {.data = show_ask_sheet, .cap = sizeof show_ask_sheet - 1u, .parts = &show_ask_spans};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    core_str_t hash_part;
    editorial_posting_answered answer;
    if (!show_ask_open(test)) return;
    show_ask_grant_approver();
    facts = show_ask_facts();
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    if (!posting_view_show_sheet(&facts, &show_ask_scratch, post_id, &buf)) {
        CHECK(test, false);
        return;
    }
    hash_part = posting_view_buf_part_of(&buf, POSTING_PART_HASH);
    CHECK_EQ_U64(test, hash_part.len, 64u);
    if (hash_part.len != 64u || hash_part.ptr == NULL) return;
    show_ask_format_args(post_id, hash_part);
    CHECK(test, show_ask_call_approve(&answer));
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_OK);
    show_ask_change_place();
    CHECK(test, show_ask_call_approve(&answer));
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, answer.reason, POSTING_REASON_PLACE_CHANGED);
}

CTEST_SUITE("posting_view_show_approve",
            {"hash_accepted_then_place_changed", t_show_approve_hash_accepted_then_place_changed})
