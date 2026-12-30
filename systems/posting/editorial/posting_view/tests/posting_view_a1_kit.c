#include "systems/posting/editorial/posting_view/tests/posting_view_a1_kit.h"

#include <string.h>

#include "rt/require.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/foreign/posting_foreign.h"

static const uint64_t a1_kit_look_conn = 13835058055282163719u;
static posting_ask_state a1_kit_ask_state;
static schedule_state a1_kit_sched;
static evtest_kit a1_kit_ask;
static _Alignas(16) unsigned char a1_kit_area[262144];
static _Alignas(16) unsigned char a1_kit_journal[4194304];
static _Alignas(16) unsigned char a1_kit_room[sizeof(posting_ask_scratch) * 2u];
static _Alignas(8) unsigned char a1_kit_req_buf[CALL_REQUEST_BYTES + 256u];
static char a1_kit_args[160];

static const ev_selector a1_kit_sel_posts[] = {{.name = "editorial.posts", .bytes = sizeof(posts_state)}};
static const ev_selector a1_kit_sel_pubs[] = {{.name = "editorial.publications", .bytes = sizeof(publications_book)}};
static const ev_selector a1_kit_sel_draft[] = {{.name = "editorial.drafting", .bytes = sizeof(drafting_state)}};
static const ev_selector a1_kit_sel_rules[] = {{.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_selector a1_kit_sel_content[] = {{.name = "posting.content", .bytes = sizeof(posting_content_state)}};
static const ev_selector a1_kit_sel_sched[] = {{.name = "editorial.schedule", .bytes = sizeof(schedule_state)}};
static const ev_selector a1_kit_sel_week[] = {{.name = "editorial.week_batch", .bytes = sizeof(week_batch_state)}};
static const ev_selector a1_kit_sel_follow[] = {{.name = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)}};
static const ev_selector a1_kit_sel_marks[] = {{.name = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)}};
static const ev_selector a1_kit_sel_alerts[] = {
    {.name = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)}};
static const ev_module a1_kit_mod_posts = {
    .name = "editorial.posts", .selectors = a1_kit_sel_posts, .selector_count = 1u, .state_bytes = sizeof(posts_state)};
static const ev_module a1_kit_mod_pubs = {
    .name = "editorial.publications", .selectors = a1_kit_sel_pubs, .selector_count = 1u,
    .state_bytes = sizeof(publications_book)};
static const ev_module a1_kit_mod_draft = {
    .name = "editorial.drafting", .selectors = a1_kit_sel_draft, .selector_count = 1u,
    .state_bytes = sizeof(drafting_state)};
static const ev_module a1_kit_mod_rules = {
    .name = "editorial.rules", .selectors = a1_kit_sel_rules, .selector_count = 1u, .state_bytes = sizeof(rules_state)};
static const ev_module a1_kit_mod_content = {
    .name = "posting.content", .selectors = a1_kit_sel_content, .selector_count = 1u,
    .state_bytes = sizeof(posting_content_state)};
static const ev_module a1_kit_mod_sched = {
    .name = "editorial.schedule", .selectors = a1_kit_sel_sched, .selector_count = 1u,
    .state_bytes = sizeof(schedule_state)};
static const ev_module a1_kit_mod_week = {
    .name = "editorial.week_batch", .selectors = a1_kit_sel_week, .selector_count = 1u,
    .state_bytes = sizeof(week_batch_state)};
static const ev_module a1_kit_mod_follow = {
    .name = "editorial.pub_follow", .selectors = a1_kit_sel_follow, .selector_count = 1u,
    .state_bytes = sizeof(pub_follow_state)};
static const ev_module a1_kit_mod_marks = {
    .name = "editorial.pub_marks", .selectors = a1_kit_sel_marks, .selector_count = 1u,
    .state_bytes = sizeof(pub_marks_state)};
static const ev_module a1_kit_mod_alerts = {
    .name = "editorial.posting_alerts", .selectors = a1_kit_sel_alerts, .selector_count = 1u,
    .state_bytes = sizeof(posting_alerts_state)};
static const ev_kind_ref a1_kit_inputs[] = {{EDITORIAL_CALL_ASKED, &call_asked_entry}};
static ev_instance a1_kit_insts[11];
static ev_instance a1_kit_shared[1];
static ev_subsystem a1_kit_sub;

static void a1_kit_seed_live_rev1(posts_entry *entry, posting_content_post *held) {
    entry->revision = 2u;
    entry->state = EDITORIAL_POST_DRAFT;
    held->revision = 2u;
    held->state = EDITORIAL_POST_DRAFT;
    held->lost_why = POSTING_APPROVAL_OLD_ONLINE;
    posting_view_bench_pubs()->records[0] = (publications_record){
        .channel = 1u, .revision = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
        .mode = EDITORIAL_MODE_API, .changed_us = POSTING_VIEW_BENCH_BASE_US};
    memcpy(posting_view_bench_pubs()->records[0].post_id, entry->post_id, EDITORIAL_ID_BYTES);
    rigor_require(publications_key(entry->post_id, 1u, 1u, posting_view_bench_pubs()->records[0].pub_id));
    posting_view_bench_pubs()->count = 1u;
    posting_view_bench_content()->pubs[0] = (posting_content_pub){
        .used = 1u, .revision = 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
        .mode = POSTING_BOOK_MODE_API, .remote_id_bytes = 2u};
    memcpy(posting_view_bench_content()->pubs[0].post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(posting_view_bench_content()->pubs[0].pub_id,
           posting_view_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    memcpy(posting_view_bench_content()->pubs[0].remote_id, "42", 2u);
}

static void a1_kit_fold_alerts(const posts_entry *entry) {
    editorial_post_scheduled sched = {.revision = 2u, .channel = 1u, .due_utc = POSTING_VIEW_SHOW_KIT_NOW + 600};
    editorial_pub_due due = {.revision = 2u, .channel = 1u, .due_utc = POSTING_VIEW_SHOW_KIT_NOW + 600};
    editorial_pub_failed fail = {.channel = 1u, .http_status = 400u};
    ev_head head = {.kind = EDITORIAL_POST_SCHEDULED, .len = sizeof sched, .time_us = POSTING_VIEW_BENCH_BASE_US};
    memcpy(sched.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(due.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    rigor_require(publications_key(entry->post_id, 2u, 1u, due.pub_id));
    rigor_require(publications_key(entry->post_id, 2u, 1u, fail.pub_id));
    rigor_require(posting_alerts_fold(posting_view_bench_alerts(), &head, &sched));
    head.kind = EDITORIAL_PUB_DUE;
    head.len = sizeof due;
    rigor_require(posting_alerts_fold(posting_view_bench_alerts(), &head, &due));
    head.kind = EDITORIAL_PUB_FAILED;
    head.len = sizeof fail;
    rigor_require(posting_alerts_fold(posting_view_bench_alerts(), &head, &fail));
}

static void a1_kit_fold_failed_change(bool can_edit, bool cancel_event) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    posting_view_bench_content()->channels[0].desc.flags =
        can_edit ? (EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE) : EDITORIAL_CHAN_CAN_DELETE;
    a1_kit_seed_live_rev1(entry, held);
    a1_kit_fold_alerts(entry);
    if (cancel_event) posting_view_bench_content()->events[0].status = POSTING_CONTENT_STATUS_CANCELLED;
    rigor_require(posts_post_content_hash(posting_view_bench_posts(), entry->post_id, entry->content_hash));
}

static void a1_kit_seed_show_case(uint32_t which) {
    static const posting_view_show_kit_case cases[SHOW_KIT_COUNT] = {
        SHOW_KIT_DRAFT_READY, SHOW_KIT_DRAFT_NEEDS, SHOW_KIT_DRAFT_TWO_SHORT, SHOW_KIT_DRAFT_TYPED,
        SHOW_KIT_APPROVED_PLANNED, SHOW_KIT_BEING_SENT, SHOW_KIT_POSTED_ADDRESS, SHOW_KIT_FAILED,
        SHOW_KIT_UNKNOWN, SHOW_KIT_MISSED, SHOW_KIT_CHANGE_CAN_EDIT, SHOW_KIT_CHANGE_NO_EDIT,
        SHOW_KIT_WITHDRAWN_ONLINE, SHOW_KIT_EVENT_HIDDEN, SHOW_KIT_EVENT_REMOVED, SHOW_KIT_REJECTED,
        SHOW_KIT_NO_DESTINATION, SHOW_KIT_CHANNEL_STOPPED, SHOW_KIT_CHANNEL_OFF, SHOW_KIT_CHANNEL_MANUAL,
        SHOW_KIT_NO_TEXT, SHOW_KIT_CYRILLIC_8192, SHOW_KIT_FOUR_PICTURES_ONE_BAD, SHOW_KIT_PUBS_17,
        SHOW_KIT_UNKNOWN_ID, SHOW_KIT_TAKEN_DOWN_TWICE};
    if (which < SHOW_KIT_COUNT) posting_view_show_kit_seed(cases[which]);
}

void a1_kit_seed_kind(posting_view_bench *bench, uint32_t which) {
    posting_view_show_kit_again(bench);
    if (which < SHOW_KIT_COUNT) {
        a1_kit_seed_show_case(which);
        return;
    }
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    if (which == A1_KIND_FAIL_NO_EDIT) a1_kit_fold_failed_change(false, false);
    else if (which == A1_KIND_FAIL_CANCELLED) a1_kit_fold_failed_change(false, true);
    else if (which == A1_KIND_FAIL_CAN_EDIT) a1_kit_fold_failed_change(true, false);
}

static bool a1_kit_find_reply(posting_view_bench *bench, const unsigned char **tail, uint32_t *tail_bytes) {
    for (uint32_t idx = 0u; idx < evtest_output_count(&bench->kit.bench); idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) return false;
        if (head.kind != EDITORIAL_CALL_REPLY || head.len < CALL_REPLY_BYTES) continue;
        *tail = payload + CALL_REPLY_BYTES;
        *tail_bytes = head.len - CALL_REPLY_BYTES;
        return true;
    }
    return false;
}

bool a1_kit_render_reply(posting_view_bench *bench, uint8_t action,
                         const unsigned char **tail, uint32_t *tail_bytes) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    editorial_posting_answered answer = {.call = {.ticket = {.conn = a1_kit_look_conn, .person = 1u, .caller = 1u},
                                                  .address = {.system = 1u, .slot = 1u}},
                                         .action = action, .outcome = 1u, .count = 16u};
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    memcpy(answer.post_id, post_id, EDITORIAL_ID_BYTES);
    *tail = NULL;
    *tail_bytes = 0u;
    if (posting_view_bench_render(bench, &answer, NULL, 0u) != EVTEST_OK) return false;
    return a1_kit_find_reply(bench, tail, tail_bytes);
}

bool a1_kit_open_show(posting_view_bench *bench, rows_data *data, rows_place *place) {
    const unsigned char *tail = NULL;
    uint32_t tail_bytes = 0u;
    if (!a1_kit_render_reply(bench, POSTING_TOOL_SHOW, &tail, &tail_bytes)) return false;
    if (!rows_data_open(data, tail, tail_bytes, &posting_columns_show_table)) return false;
    *place = (rows_place){0};
    return rows_data_next(data, place);
}

static void a1_kit_fill_insts_tail(void) {
    a1_kit_insts[6] = (ev_instance){.module = &a1_kit_mod_week, .state = posting_view_bench_week_batch(),
                                    .state_bytes = sizeof(week_batch_state)};
    a1_kit_insts[7] = (ev_instance){.module = &a1_kit_mod_follow, .state = posting_view_bench_follow(),
                                    .state_bytes = sizeof(pub_follow_state)};
    a1_kit_insts[8] = (ev_instance){.module = &a1_kit_mod_marks, .state = posting_view_bench_marks(),
                                    .state_bytes = sizeof(pub_marks_state)};
    a1_kit_insts[9] = (ev_instance){.module = &a1_kit_mod_alerts, .state = posting_view_bench_alerts(),
                                    .state_bytes = sizeof(posting_alerts_state)};
    a1_kit_insts[10] = (ev_instance){.module = &a1_kit_mod_content, .state = posting_view_bench_content(),
                                     .state_bytes = sizeof(posting_content_state)};
    a1_kit_shared[0] = a1_kit_insts[10];
}

static void a1_kit_fill_insts(void) {
    a1_kit_insts[0] = (ev_instance){.module = &posting_ask_module, .state = &a1_kit_ask_state,
                                    .state_bytes = sizeof a1_kit_ask_state};
    a1_kit_insts[1] = (ev_instance){.module = &a1_kit_mod_posts, .state = posting_view_bench_posts(),
                                    .state_bytes = sizeof(posts_state)};
    a1_kit_insts[2] = (ev_instance){.module = &a1_kit_mod_pubs, .state = posting_view_bench_pubs(),
                                    .state_bytes = sizeof(publications_book)};
    a1_kit_insts[3] = (ev_instance){.module = &a1_kit_mod_draft, .state = posting_view_bench_drafting(),
                                    .state_bytes = sizeof(drafting_state)};
    a1_kit_insts[4] = (ev_instance){.module = &a1_kit_mod_rules, .state = posting_view_bench_rules(),
                                    .state_bytes = sizeof(rules_state)};
    a1_kit_insts[5] = (ev_instance){.module = &a1_kit_mod_sched, .state = &a1_kit_sched,
                                    .state_bytes = sizeof(schedule_state)};
    a1_kit_fill_insts_tail();
}

static void a1_kit_grant_access(void) {
    a1_kit_ask_state.access.editors[0] = (posting_ask_editor){.person = 9u, .role = 1u, .used = 1u};
    a1_kit_ask_state.access.editor_count = 1u;
    a1_kit_ask_state.access.approvers[0] = (posting_ask_approver){.person = 9u, .enabled = 1u, .used = 1u};
    a1_kit_ask_state.access.approver_count = 1u;
}

bool a1_kit_open(posting_view_bench *bench) {
    evwire_report report;
    evtest_config cfg;
    evtest_kit_config extra;
    if (!posting_view_show_kit_open(bench)) return false;
    memset(&a1_kit_ask_state, 0, sizeof a1_kit_ask_state);
    schedule_init(&a1_kit_sched);
    a1_kit_fill_insts();
    a1_kit_sub = (ev_subsystem){.name = "editorial", .catalog = &editorial_catalog,
                                .instances = a1_kit_insts, .instance_count = 10u};
    cfg = (evtest_config){.system_name = "posting", .subsystem = &a1_kit_sub, .shared = a1_kit_shared,
                          .shared_count = 1u, .foreign = &posting_foreign, .module = "editorial.posting_ask",
                          .area = a1_kit_area, .area_bytes = sizeof a1_kit_area, .scratch = a1_kit_room,
                          .scratch_bytes = sizeof a1_kit_room, .system_number = 1u};
    extra = (evtest_kit_config){.journal = a1_kit_journal, .journal_bytes = sizeof a1_kit_journal,
                                .step_bytes = 131072u, .inputs = a1_kit_inputs, .input_count = 1u};
    if (evtest_kit_open(&a1_kit_ask, &cfg, &extra, &report) != EVTEST_OK) return false;
    a1_kit_grant_access();
    return true;
}

static void a1_kit_pack_approve(core_str_t hash, const call_request *req) {
    char id_hex[33];
    posting_view_bench_hex(posting_view_bench_posts()->entries[0].post_id, EDITORIAL_ID_BYTES, id_hex);
    id_hex[32] = '\0';
    memcpy(a1_kit_args, "{\"post_id\":\"", 12u);
    memcpy(a1_kit_args + 12u, id_hex, 32u);
    memcpy(a1_kit_args + 44u, "\",\"content_hash\":\"", 18u);
    memcpy(a1_kit_args + 62u, hash.ptr, 64u);
    memcpy(a1_kit_args + 126u, "\"}", 3u);
    memcpy(a1_kit_req_buf, req, sizeof *req);
    memcpy(a1_kit_req_buf + sizeof *req, a1_kit_args, 128u);
}

bool a1_kit_call_approve(core_str_t hash, editorial_posting_answered *ans) {
    call_request req = {.ticket = {.conn = 1u, .person = 9u, .tool = POSTING_TOOL_APPROVE, .caller = 1u},
                        .starts = 100u, .args_bytes = 128u, .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    evtest_event event = {.kind = EDITORIAL_CALL_ASKED, .payload = a1_kit_req_buf,
                          .len = CALL_REQUEST_BYTES + 128u,
                          .time_us = (int64_t)POSTING_VIEW_SHOW_KIT_NOW * 1000000};
    a1_kit_pack_approve(hash, &req);
    if (evtest_kit_step(&a1_kit_ask, &event) != EVTEST_OK) return false;
    for (uint32_t idx = 0u; idx < evtest_output_count(&a1_kit_ask.bench); idx++) {
        ev_head head;
        const unsigned char *bytes = NULL;
        if (evtest_output(&a1_kit_ask.bench, idx, &head, &bytes) &&
            head.kind == EDITORIAL_POSTING_ANSWERED && head.len >= sizeof *ans) {
            memcpy(ans, bytes, sizeof *ans);
            return true;
        }
    }
    return false;
}
