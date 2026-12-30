#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"
#include "systems/posting/foreign/posting_foreign.h"

static const uint64_t show_edge_look_conn = 13835058055282163719u;

static posting_view_bench show_edge_bench;
static posting_ask_state show_edge_ask_state;
static schedule_state show_edge_schedule;
static evtest_kit show_edge_kit;
static _Alignas(16) unsigned char show_edge_area[262144];
static _Alignas(16) unsigned char show_edge_journal[262144];
static _Alignas(16) unsigned char show_edge_room[sizeof(posting_ask_scratch) * 2u];
static _Alignas(8) unsigned char show_edge_req_buf[CALL_REQUEST_BYTES + 256u];
static char show_edge_args[160];
static char show_edge_digits[ROWS_DIGITS_BYTES];
static char show_edge_cyrillic[8193];
static char show_edge_long_url[513];
static char show_edge_pic_url[257];
static uint8_t show_edge_other_event[EDITORIAL_ID_BYTES];
static char show_edge_json[65536];
static char show_edge_clean[16384];
static json_writer_t show_edge_writer;
static _Alignas(16) unsigned char show_edge_dom_mem[65536];
static rows_data show_edge_data;
static publications_channel_view show_edge_expected[17];

typedef struct show_edge_reply {
    call_reply fixed;
    const unsigned char *tail;
    uint32_t tail_bytes;
} show_edge_reply;

static const ev_selector show_edge_posts_sel[] = {{.name = "editorial.posts", .bytes = sizeof(posts_state)}};
static const ev_selector show_edge_pubs_sel[] = {{.name = "editorial.publications", .bytes = sizeof(publications_book)}};
static const ev_selector show_edge_draft_sel[] = {{.name = "editorial.drafting", .bytes = sizeof(drafting_state)}};
static const ev_selector show_edge_rules_sel[] = {{.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_selector show_edge_content_sel[] = {{.name = "posting.content", .bytes = sizeof(posting_content_state)}};
static const ev_selector show_edge_sched_sel[] = {{.name = "editorial.schedule", .bytes = sizeof(schedule_state)}};
static const ev_selector show_edge_week_sel[] = {{.name = "editorial.week_batch", .bytes = sizeof(week_batch_state)}};
static const ev_selector show_edge_follow_sel[] = {{.name = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)}};
static const ev_selector show_edge_marks_sel[] = {{.name = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)}};
static const ev_selector show_edge_alerts_sel[] = {{.name = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)}};

static const ev_module show_edge_posts_mod = {
    .name = "editorial.posts", .selectors = show_edge_posts_sel, .selector_count = 1u, .state_bytes = sizeof(posts_state)};
static const ev_module show_edge_pubs_mod = {
    .name = "editorial.publications", .selectors = show_edge_pubs_sel, .selector_count = 1u, .state_bytes = sizeof(publications_book)};
static const ev_module show_edge_draft_mod = {
    .name = "editorial.drafting", .selectors = show_edge_draft_sel, .selector_count = 1u, .state_bytes = sizeof(drafting_state)};
static const ev_module show_edge_rules_mod = {
    .name = "editorial.rules", .selectors = show_edge_rules_sel, .selector_count = 1u, .state_bytes = sizeof(rules_state)};
static const ev_module show_edge_content_mod = {
    .name = "posting.content", .selectors = show_edge_content_sel, .selector_count = 1u, .state_bytes = sizeof(posting_content_state)};
static const ev_module show_edge_sched_mod = {
    .name = "editorial.schedule", .selectors = show_edge_sched_sel, .selector_count = 1u, .state_bytes = sizeof(schedule_state)};
static const ev_module show_edge_week_mod = {
    .name = "editorial.week_batch", .selectors = show_edge_week_sel, .selector_count = 1u, .state_bytes = sizeof(week_batch_state)};
static const ev_module show_edge_follow_mod = {
    .name = "editorial.pub_follow", .selectors = show_edge_follow_sel, .selector_count = 1u, .state_bytes = sizeof(pub_follow_state)};
static const ev_module show_edge_marks_mod = {
    .name = "editorial.pub_marks", .selectors = show_edge_marks_sel, .selector_count = 1u, .state_bytes = sizeof(pub_marks_state)};
static const ev_module show_edge_alerts_mod = {
    .name = "editorial.posting_alerts", .selectors = show_edge_alerts_sel, .selector_count = 1u, .state_bytes = sizeof(posting_alerts_state)};

static const ev_kind_ref show_edge_inputs[] = {{EDITORIAL_CALL_ASKED, &call_asked_entry}};
static ev_instance show_edge_instances[11];
static ev_instance show_edge_shared[1];

static void show_edge_fill_instances(void) {
    show_edge_instances[0] = (ev_instance){.module = &posting_ask_module, .state = &show_edge_ask_state, .state_bytes = sizeof show_edge_ask_state};
    show_edge_instances[1] = (ev_instance){.module = &show_edge_posts_mod, .state = posting_view_bench_posts(), .state_bytes = sizeof(posts_state)};
    show_edge_instances[2] = (ev_instance){.module = &show_edge_pubs_mod, .state = posting_view_bench_pubs(), .state_bytes = sizeof(publications_book)};
    show_edge_instances[3] = (ev_instance){.module = &show_edge_draft_mod, .state = posting_view_bench_drafting(), .state_bytes = sizeof(drafting_state)};
    show_edge_instances[4] = (ev_instance){.module = &show_edge_rules_mod, .state = posting_view_bench_rules(), .state_bytes = sizeof(rules_state)};
    show_edge_instances[5] = (ev_instance){.module = &show_edge_sched_mod, .state = &show_edge_schedule, .state_bytes = sizeof(schedule_state)};
    show_edge_instances[6] = (ev_instance){.module = &show_edge_week_mod, .state = posting_view_bench_week_batch(), .state_bytes = sizeof(week_batch_state)};
    show_edge_instances[7] = (ev_instance){.module = &show_edge_follow_mod, .state = posting_view_bench_follow(), .state_bytes = sizeof(pub_follow_state)};
    show_edge_instances[8] = (ev_instance){.module = &show_edge_marks_mod, .state = posting_view_bench_marks(), .state_bytes = sizeof(pub_marks_state)};
    show_edge_instances[9] = (ev_instance){.module = &show_edge_alerts_mod, .state = posting_view_bench_alerts(), .state_bytes = sizeof(posting_alerts_state)};
    show_edge_instances[10] = (ev_instance){.module = &show_edge_content_mod,
                                            .state = posting_view_bench_content(),
                                            .state_bytes = sizeof(posting_content_state)};
    show_edge_shared[0] = show_edge_instances[10];
}

static bool show_edge_open_ask(ctest_t *test) {
    evwire_report report;
    static ev_subsystem sub;
    evtest_config cfg;
    evtest_kit_config extra;
    memset(&show_edge_ask_state, 0, sizeof show_edge_ask_state);
    schedule_init(&show_edge_schedule);
    show_edge_fill_instances();
    sub = (ev_subsystem){.name = "editorial", .catalog = &editorial_catalog, .instances = show_edge_instances, .instance_count = 10u};
    cfg = (evtest_config){.system_name = "posting", .subsystem = &sub, .shared = show_edge_shared, .shared_count = 1u,
                          .foreign = &posting_foreign, .module = "editorial.posting_ask", .area = show_edge_area,
                          .area_bytes = sizeof show_edge_area, .scratch = show_edge_room,
                          .scratch_bytes = sizeof show_edge_room, .system_number = 1u};
    extra = (evtest_kit_config){.journal = show_edge_journal, .journal_bytes = sizeof show_edge_journal,
                                .step_bytes = 131072u, .inputs = show_edge_inputs, .input_count = 1u};
    CHECK_EQ_I64(test, evtest_kit_open(&show_edge_kit, &cfg, &extra, &report), EVTEST_OK);
    CHECK(test, posting_view_show_kit_open(&show_edge_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    show_edge_ask_state.access.editors[0] = (posting_ask_editor){.person = 9u, .role = 1u, .used = 1u};
    show_edge_ask_state.access.editor_count = 1u;
    show_edge_ask_state.access.approvers[0] = (posting_ask_approver){.person = 9u, .enabled = 1u, .used = 1u};
    show_edge_ask_state.access.approver_count = 1u;
    return true;
}

static bool show_edge_look(show_edge_reply *out) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = show_edge_look_conn, .person = 1u, .caller = 1u},
                                               .address = {.system = 1u, .slot = 1u}},
                                      .action = POSTING_TOOL_SHOW, .outcome = 1u, .has_blob = 1u};
    ev_head head;
    const unsigned char *payload = NULL;
    *out = (show_edge_reply){0};
    posting_view_bench_id(ans.post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    if (posting_view_bench_render(&show_edge_bench, &ans, NULL, 0u) != EVTEST_OK) return false;
    if (posting_view_bench_count(&show_edge_bench, EDITORIAL_IO_BLOB_PART) != 0u) return false;
    if (posting_view_bench_count(&show_edge_bench, EDITORIAL_IO_BLOB_CLOSE) != 0u) return false;
    if (!evtest_output(&show_edge_bench.kit.bench, 0u, &head, &payload) || head.len < CALL_REPLY_BYTES) return false;
    memcpy(&out->fixed, payload, sizeof out->fixed);
    out->tail = payload + CALL_REPLY_BYTES;
    out->tail_bytes = head.len - CALL_REPLY_BYTES;
    return true;
}

static core_str_t show_edge_cell(const rows_data *data, rows_place place, const char *name) {
    return rows_data_text(data, place, core_str_from_cstr(name), show_edge_digits);
}

static void show_edge_expect(ctest_t *test, rows_place place, const char *name, const char *want) {
    core_str_t got = show_edge_cell(&show_edge_data, place, name);
    if (want == NULL) {
        CHECK(test, got.ptr == NULL);
        return;
    }
    CHECK_EQ_U64(test, got.len, strlen(want));
    if (got.ptr != NULL) CHECK_EQ_MEM(test, got.ptr, got.len, want, strlen(want));
}

static bool show_edge_find_answered(editorial_posting_answered *answer) {
    uint32_t count = evtest_output_count(&show_edge_kit.bench);
    for (uint32_t idx = 0u; idx < count; idx++) {
        ev_head head;
        const unsigned char *bytes = NULL;
        if (!evtest_output(&show_edge_kit.bench, idx, &head, &bytes)) continue;
        if (head.kind == EDITORIAL_POSTING_ANSWERED && head.len >= sizeof *answer) {
            memcpy(answer, bytes, sizeof *answer);
            return true;
        }
    }
    return false;
}

static bool show_edge_call_approve(const uint8_t post_id[EDITORIAL_ID_BYTES], core_str_t hash,
                                   editorial_posting_answered *answer) {
    char id_hex[33];
    uint32_t safe_len = 0u;
    call_request req = {.ticket = {.conn = 1u, .person = 9u, .tool = POSTING_TOOL_APPROVE, .caller = 1u},
                        .starts = 100u, .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    evtest_event event = {.kind = EDITORIAL_CALL_ASKED, .payload = show_edge_req_buf,
                          .time_us = (int64_t)POSTING_VIEW_SHOW_KIT_NOW * 1000000};
    posting_view_bench_hex(post_id, EDITORIAL_ID_BYTES, id_hex);
    memcpy(show_edge_args, "{\"post_id\":\"", 12u);
    memcpy(show_edge_args + 12u, id_hex, 32u);
    memcpy(show_edge_args + 44u, "\",\"content_hash\":\"", 18u);
    memcpy(show_edge_args + 62u, hash.ptr, 64u);
    memcpy(show_edge_args + 126u, "\"}", 3u);
    if (!core_narrow_u32(strlen(show_edge_args), &safe_len)) return false;
    req.args_bytes = safe_len;
    memcpy(show_edge_req_buf, &req, sizeof req);
    memcpy(show_edge_req_buf + sizeof req, show_edge_args, safe_len);
    event.len = (uint32_t)sizeof req + safe_len;
    if (evtest_kit_step(&show_edge_kit, &event) != EVTEST_OK) return false;
    return show_edge_find_answered(answer);
}

static void show_edge_reset_draft_place(void) {
    posting_route_id *slot = &posting_view_bench_content()->places.channel_route_ids[0].items[0];
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_DRAFT;
    posting_view_bench_content()->posts[0].state = EDITORIAL_POST_DRAFT;
    posting_view_bench_content()->posts[0].has_approval = 0u;
    slot->len = 14u;
    memcpy(slot->value, "-1009999999999", 14u);
}

static bool show_edge_open_first_row(show_edge_reply *reply, rows_place *place) {
    if (!show_edge_look(reply)) return false;
    if (!rows_data_open(&show_edge_data, reply->tail, reply->tail_bytes, &posting_columns_show_table)) return false;
    *place = (rows_place){0};
    return rows_data_next(&show_edge_data, place);
}

static void t_show_edge_hash_approve_and_place_change(ctest_t *test) {
    show_edge_reply reply;
    rows_place place = {0};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    core_str_t first_hash;
    core_str_t second_hash;
    char saved_hash[65];
    editorial_posting_answered answer;
    CHECK(test, show_edge_open_ask(test));
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    CHECK(test, show_edge_open_first_row(&reply, &place));
    first_hash = show_edge_cell(&show_edge_data, place, "hash");
    CHECK_EQ_U64(test, first_hash.len, 64u);
    memcpy(saved_hash, first_hash.ptr, 64u);
    saved_hash[64] = '\0';
    CHECK(test, show_edge_call_approve(post_id, (core_str_t){saved_hash, 64u}, &answer));
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_OK);
    show_edge_reset_draft_place();
    CHECK(test, show_edge_call_approve(post_id, (core_str_t){saved_hash, 64u}, &answer));
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, answer.reason, POSTING_REASON_PLACE_CHANGED);
    CHECK(test, show_edge_open_first_row(&reply, &place));
    second_hash = show_edge_cell(&show_edge_data, place, "hash");
    CHECK(test, memcmp(saved_hash, second_hash.ptr, 64u) != 0);
    CHECK(test, show_edge_call_approve(post_id, second_hash, &answer));
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_OK);
}

typedef struct show_edge_ticket_spec {
    const char *name;
    int64_t price;
    uint32_t slot;
    uint8_t per_couple;
    uint8_t reserved[3];
} show_edge_ticket_spec;

static void show_edge_seed_ticket(drafting_event *draft, const show_edge_ticket_spec *spec) {
    calendar_ticket_row *ticket = &draft->tickets[spec->slot];
    draft->has_tickets = 1u;
    if (spec->slot + 1u > draft->tickets_count) draft->tickets_count = (uint8_t)(spec->slot + 1u);
    *ticket = (calendar_ticket_row){.price = spec->price, .per_couple = spec->per_couple,
                                    .en_len = (uint8_t)strlen(spec->name)};
    memcpy(ticket->name_en, spec->name, ticket->en_len);
}

static void t_show_edge_prices_only_own_event(ctest_t *test) {
    show_edge_reply reply;
    rows_place place = {0};
    drafting_event *own = &posting_view_bench_drafting()->events[0];
    drafting_event *other = &posting_view_bench_drafting()->events[1];
    const show_edge_ticket_spec first = {.slot = 0u, .name = "Standard", .price = 2000};
    const show_edge_ticket_spec second = {.slot = 1u, .name = "Table", .price = 10000, .per_couple = 1u};
    const show_edge_ticket_spec wrong = {.slot = 0u, .name = "WrongEvent", .price = 99999};
    CHECK(test, posting_view_show_kit_open(&show_edge_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    posting_view_bench_id(own->event_id, 0x20u, POSTING_VIEW_SHOW_KIT_EVENT);
    own->used = 1u;
    show_edge_seed_ticket(own, &first);
    show_edge_seed_ticket(own, &second);
    posting_view_bench_id(show_edge_other_event, 0x20u, 77u);
    memcpy(other->event_id, show_edge_other_event, EDITORIAL_ID_BYTES);
    other->used = 1u;
    show_edge_seed_ticket(other, &wrong);
    CHECK(test, show_edge_open_first_row(&reply, &place));
    show_edge_expect(test, place, "prices", "Standard 20.00\xc2\xa0\xe2\x82\xac\nTable 100.00\xc2\xa0\xe2\x82\xac for two");
    own->used = 0u;
    CHECK(test, show_edge_open_first_row(&reply, &place));
    show_edge_expect(test, place, "prices", NULL);
}

static void t_show_edge_deed_change_and_channel_states(ctest_t *test) {
    show_edge_reply reply;
    rows_place place = {0};
    CHECK(test, posting_view_show_kit_open(&show_edge_bench));
    posting_view_show_kit_seed(SHOW_KIT_CHANGE_CAN_EDIT);
    posting_view_bench_content()->channels[0].desc.service = CHANNELS_SERVICE_BOT;
    posting_view_bench_pubs()->records[0].remote_id_bytes = 2u;
    memcpy(posting_view_bench_pubs()->remote_ids[0], "99", 2u);
    CHECK(test, show_edge_open_first_row(&reply, &place));
    show_edge_expect(test, place, "deed", "2");
    show_edge_expect(test, place, "can_delete", "1");
    show_edge_expect(test, place, "channel_state", "on");
    posting_view_bench_content()->channels[0].enabled = 0u;
    CHECK(test, show_edge_open_first_row(&reply, &place));
    show_edge_expect(test, place, "channel_state", "disabled");
    posting_view_bench_content()->channels[0].has_desc = 0u;
    posting_view_bench_content()->channels[0].has_set = 0u;
    CHECK(test, show_edge_open_first_row(&reply, &place));
    show_edge_expect(test, place, "channel_state", NULL);
    show_edge_expect(test, place, "can_delete", "0");
}

static void show_edge_check_text_raw(ctest_t *test, const char *text, size_t len) {
    show_edge_reply reply;
    rows_place place = {0};
    core_str_t got;
    posts_state *posts = posting_view_bench_posts();
    posts->entries[0].text_bytes = (uint16_t)len;
    if (len > 0u) memcpy(posts->texts[0], text, len);
    CHECK(test, show_edge_open_first_row(&reply, &place));
    got = show_edge_cell(&show_edge_data, place, "text");
    if (len == 0u) {
        CHECK(test, got.ptr == NULL);
        return;
    }
    CHECK_EQ_MEM(test, got.ptr, got.len, text, len);
}

static void t_show_edge_text_special_and_length(ctest_t *test) {
    static const char special[] = "a\tb\xe2\x80\x8b\nplace: x\x01\x7f\xc0\xaf";
    CHECK(test, posting_view_show_kit_open(&show_edge_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    show_edge_check_text_raw(test, "", 0u);
    show_edge_check_text_raw(test, "z", 1u);
    show_edge_check_text_raw(test, special, sizeof special - 1u);
    posting_view_show_kit_cyrillic(show_edge_cyrillic);
    show_edge_check_text_raw(test, show_edge_cyrillic, 8192u);
}

static core_str_t show_edge_shown(void *ctx, uint8_t kind, core_str_t in_text) {
    (void)ctx;
    (void)kind;
    return in_text;
}

static const json_value_t *show_edge_dom(ctest_t *test, const rows_data *data, rows_place place,
                                         core_arena_t *arena) {
    rows_words words = {.place = show_edge_clean, .capacity = sizeof show_edge_clean,
                        .shown = show_edge_shown, .broken = core_str_from_cstr("broken")};
    core_buf_t out;
    const json_value_t *root = NULL;
    size_t err_off = 0u;
    (void)core_buf_init(&out, show_edge_json, sizeof show_edge_json);
    CHECK(test, json_w_init(&show_edge_writer, &out));
    CHECK(test, rows_data_write(data, place, &words, &show_edge_writer));
    (void)core_arena_init(arena, show_edge_dom_mem, sizeof show_edge_dom_mem);
    CHECK_EQ_I64(test, json_parse(arena, core_buf_str(&out), NULL, (json_output_t){&root, &err_off}), JSON_OK);
    return root;
}

static void show_edge_check_json_str(ctest_t *test, const json_value_t *obj, const char *key, const char *want) {
    const json_value_t *val = json_obj_get(obj, core_str_from_cstr(key));
    core_str_t got = {0};
    if (want == NULL) {
        CHECK(test, val == NULL);
        return;
    }
    CHECK(test, json_get_str(val, &got));
    if (got.ptr != NULL) CHECK_EQ_MEM(test, got.ptr, got.len, want, strlen(want));
}

typedef struct show_edge_list_expect {
    const char *list_name;
    uint64_t want_rest;
    uint32_t want_count;
    uint32_t reserved;
} show_edge_list_expect;

static void show_edge_check_lists_count(ctest_t *test, rows_place parent, const show_edge_list_expect *expect) {
    core_arena_t arena;
    const json_value_t *root = show_edge_dom(test, &show_edge_data, parent, &arena);
    const json_value_t *arr = json_obj_get(root, core_str_from_cstr(expect->list_name));
    CHECK(test, json_type(arr) == JSON_ARRAY);
    CHECK_EQ_U64(test, json_len(arr), expect->want_count);
    if (strcmp(expect->list_name, "places") == 0) {
        CHECK_EQ_U64(test, rows_data_rest(&show_edge_data, parent, POSTING_COLUMNS_SHAPE_PLACE), expect->want_rest);
    }
}

static void show_edge_check_places_order(ctest_t *test, rows_place place) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    core_arena_t arena;
    const json_value_t *root = show_edge_dom(test, &show_edge_data, place, &arena);
    const json_value_t *arr = json_obj_get(root, core_str_from_cstr("places"));
    size_t total;
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    total = publications_by_post(posting_view_bench_pubs(), post_id, show_edge_expected, 17u);
    CHECK_EQ_U64(test, total, 17u);
    for (uint32_t idx = 0u; idx < 16u; idx++) {
        char want_hex[33];
        posting_view_bench_hex(show_edge_expected[idx + 1u].pub_id, EDITORIAL_ID_BYTES, want_hex);
        want_hex[32] = '\0';
        show_edge_check_json_str(test, json_at(arr, idx), "id", want_hex);
    }
}

static void t_show_edge_pictures_places_and_order(ctest_t *test) {
    static const show_edge_list_expect pics_four = {.list_name = "pictures", .want_count = 4u};
    static const show_edge_list_expect places_16 = {.list_name = "places", .want_count = 16u, .want_rest = 1u};
    show_edge_reply reply;
    rows_place place = {0};
    core_arena_t arena;
    const json_value_t *root;
    const json_value_t *pic;
    CHECK(test, posting_view_show_kit_open(&show_edge_bench));
    posting_view_show_kit_seed(SHOW_KIT_FOUR_PICTURES_ONE_BAD);
    CHECK(test, show_edge_open_first_row(&reply, &place));
    show_edge_check_lists_count(test, place, &pics_four);
    root = show_edge_dom(test, &show_edge_data, place, &arena);
    pic = json_at(json_obj_get(root, core_str_from_cstr("pictures")), 3u);
    show_edge_check_json_str(test, pic, "name", "four");
    show_edge_check_json_str(test, pic, "picture", NULL);
    CHECK(test, posting_view_show_kit_open(&show_edge_bench));
    posting_view_show_kit_seed(SHOW_KIT_PUBS_17);
    CHECK(test, show_edge_open_first_row(&reply, &place));
    show_edge_check_lists_count(test, place, &places_16);
    show_edge_check_places_order(test, place);
}

static void show_edge_seed_max_reply(void) {
    posting_content_event *event = &posting_view_bench_content()->events[0];
    publications_book *pubs = posting_view_bench_pubs();
    static const char prefix[] = "https://cdn.example.test/img/";
    memcpy(show_edge_pic_url, prefix, sizeof prefix - 1u);
    memset(show_edge_pic_url + sizeof prefix - 1u, 'p', 256u - (sizeof prefix - 1u));
    for (uint32_t idx = 0u; idx < 4u; idx++) {
        event->images[idx].url_len = 256u;
        memcpy(event->images[idx].url, show_edge_pic_url, 256u);
    }
    posting_view_show_kit_cyrillic(show_edge_cyrillic);
    posting_view_bench_posts()->entries[0].text_bytes = 8192u;
    memcpy(posting_view_bench_posts()->texts[0], show_edge_cyrillic, 8192u);
    memset(show_edge_long_url, 'u', 512u);
    show_edge_long_url[512] = '\0';
    for (uint32_t idx = 0u; idx < 16u; idx++) {
        posting_view_bench_pub_spec spec = {.num = idx + 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
                                            .stamp_us = POSTING_VIEW_BENCH_BASE_US + (int64_t)idx,
                                            .url = show_edge_long_url};
        posting_view_bench_seed_pub(&spec);
        posting_view_bench_id(pubs->records[idx].post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
        pubs->records[idx].revision = idx + 1u;
    }
}

static void t_show_edge_largest_reply(ctest_t *test) {
    static const show_edge_list_expect pics_four = {.list_name = "pictures", .want_count = 4u};
    static const show_edge_list_expect places_16 = {.list_name = "places", .want_count = 16u};
    show_edge_reply reply;
    rows_place place = {0};
    rows_place bad = {0};
    CHECK(test, posting_view_show_kit_open(&show_edge_bench));
    posting_view_show_kit_seed(SHOW_KIT_FOUR_PICTURES_ONE_BAD);
    show_edge_seed_max_reply();
    CHECK(test, show_edge_open_first_row(&reply, &place));
    CHECK(test, reply.tail_bytes > 0u && reply.tail_bytes <= 65488u);
    CHECK(test, !rows_data_unnamed(&show_edge_data, &bad));
    CHECK(test, !rows_data_idless(&show_edge_data, &bad));
    show_edge_check_lists_count(test, place, &pics_four);
    show_edge_check_lists_count(test, place, &places_16);
}

static void t_show_edge_missing_event_and_channel(ctest_t *test) {
    show_edge_reply reply;
    rows_place place = {0};
    CHECK(test, posting_view_show_kit_open(&show_edge_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    posting_view_bench_content()->events[0].used = 0u;
    posting_view_bench_drafting()->channels[0].used = 0u;
    CHECK(test, show_edge_open_first_row(&reply, &place));
    show_edge_expect(test, place, "title", NULL);
    show_edge_expect(test, place, "day", NULL);
    show_edge_expect(test, place, "starts", NULL);
    show_edge_expect(test, place, "prices", NULL);
    show_edge_expect(test, place, "channel", "Channel 1");
    show_edge_expect(test, place, "unread", "60");
}

CTEST_SUITE("posting_view_show_edge",
            {"hash_approve_and_place_change", t_show_edge_hash_approve_and_place_change},
            {"prices_only_own_event", t_show_edge_prices_only_own_event},
            {"deed_change_and_channel_states", t_show_edge_deed_change_and_channel_states},
            {"text_special_and_length", t_show_edge_text_special_and_length},
            {"pictures_places_and_order", t_show_edge_pictures_places_and_order},
            {"largest_reply", t_show_edge_largest_reply},
            {"missing_event_and_channel", t_show_edge_missing_event_and_channel})
