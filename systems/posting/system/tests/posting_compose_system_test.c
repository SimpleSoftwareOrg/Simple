#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_args_kit.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

enum { COMPOSE_SYS_PERSON = 20, COMPOSE_SYS_TOOL = 22 };

static const char COMPOSE_SYS_ARGS[] =
    "{\"key\":\"week-40\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":1800086400,\"text\":\"Round-up of the week\"}";
static const char COMPOSE_SYS_OTHER[] =
    "{\"key\":\"week-40\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":1800086400,\"text\":\"A second text\"}";
static const char COMPOSE_SYS_BRAND_2[] =
    "{\"key\":\"week-40\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":1800086400,\"text\":\"Second brand\"}";
static const char COMPOSE_SYS_LIVE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static posting_bench compose_sys_bench;
static uint64_t compose_sys_starts;
static unsigned char compose_sys_call[CALL_REQUEST_BYTES + 512];
static char compose_sys_args[256];
static char compose_sys_reply[2048];
static char compose_sys_post[33];
static char compose_sys_hash[65];

static bool compose_sys_error(void) {
    const posting_bench_record *record = posting_bench_first_kind(&compose_sys_bench, EDITORIAL_CALL_REPLY);
    call_reply reply;
    core_buf_t text;
    if (record == NULL || record->head.len < sizeof reply) return true;
    memcpy(&reply, record->payload, sizeof reply);
    if (!core_buf_init(&text, compose_sys_reply, sizeof compose_sys_reply - 1u)) return true;
    if (rows_render(record->payload + sizeof reply, record->head.len - CALL_REPLY_BYTES, &text) != ROWS_RENDERED) return true;
    compose_sys_reply[text.len] = '\0';
    return reply.is_error != 0;
}

static bool compose_sys_tool(ctest_t *test, uint16_t tool, const char *args) {
    call_request request;
    size_t args_len = strlen(args);
    memset(compose_sys_reply, 0, sizeof compose_sys_reply);
    memset(&request, 0, sizeof request);
    request.ticket = (call_ticket){.conn = 9000u, .person = COMPOSE_SYS_PERSON, .tool = tool, .caller = 1u};
    request.starts = compose_sys_starts;
    request.address = (call_address){.system = 1u, .slot = EDITORIAL_SCOPE};
    request.args_bytes = (uint32_t)args_len;
    memcpy(compose_sys_call, &request, sizeof request);
    memcpy(compose_sys_call + sizeof request, args, args_len);
    CHECK_EQ_I64(test, posting_bench_routed(&compose_sys_bench, POSTING_FOREIGN_CALL_REQUEST_7, compose_sys_call,
                                            (uint32_t)(sizeof request + args_len)), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&compose_sys_bench, EDITORIAL_CALL_REPLY), 1);
    if (compose_sys_error()) return false;
    CHECK(test, posting_args_kit_served(EDITORIAL_SCOPE, tool, args));
    return true;
}

static bool compose_sys_field(const char *name, char *out, size_t width) {
    const char *found = strstr(compose_sys_reply, name);
    if (found == NULL || strlen(found) < strlen(name) + width) return false;
    memcpy(out, found + strlen(name), width);
    out[width] = '\0';
    return true;
}

static evstep_rc compose_sys_channel(uint8_t enabled) {
    unsigned char payload[sizeof(editorial_channel_set) + 4u];
    editorial_channel_set req = {.channel = 1u, .mode = 1u, .enabled = enabled, .lang_count = 1u, .name_bytes = 4u};
    memcpy(payload, &req, sizeof req);
    memcpy(payload + sizeof req, "chan", 4u);
    return posting_bench_step(&compose_sys_bench, EDITORIAL_CHANNEL_SET, payload, sizeof payload);
}

static evstep_rc compose_sys_route(uint16_t route_id, uint8_t kind_mask, uint8_t enabled) {
    editorial_route_set req = {.route_id = route_id, .channel = 1u, .brand = 1u, .kind_mask = kind_mask,
                               .enabled = enabled, .lang = {'e', 'n'}};
    return posting_bench_step(&compose_sys_bench, EDITORIAL_ROUTE_SET, &req, sizeof req);
}

static evstep_rc compose_sys_event(uint32_t num) {
    calendar_event_set event = {.start_utc = POSTING_BENCH_START_UTC + 86400, .end_utc = POSTING_BENCH_START_UTC + 97200,
                                .brand = 1u, .status = 1u};
    posting_bench_id(event.event_id, 0xE1u, num);
    return posting_bench_routed(&compose_sys_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

static void compose_sys_setup(ctest_t *test) {
    editorial_posting_editor_set editor = {.person = COMPOSE_SYS_PERSON, .role = 2u};
    editorial_posting_approver_set approver = {.person = COMPOSE_SYS_PERSON, .enabled = 1u};
    ev_started started = {.starts = 1u};
    e2e_chan_spec channel = {.channel = 1u, .mode = 1u, .outcome_class = 2u, .service = 1u};
    posting_bench *bench = &compose_sys_bench;
    compose_sys_starts = started.starts;
    CHECK(test, e2e_open(bench));
    CHECK_EQ_I64(test, posting_bench_step(bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(bench, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(bench, EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_channel(bench, &channel), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_plain_rule(bench, channel.channel, 0u), EVSTEP_DONE);
    CHECK_EQ_I64(test, compose_sys_channel(1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(bench, 1u, 1u, "-1009998887776"), EVSTEP_DONE);
}

static uint32_t compose_sys_sends(void) {
    return e2e_area_count_kind(&compose_sys_bench, CHANNELS_OUTCALL_REQUEST);
}

static uint8_t compose_sys_state(void) {
    return posting_bench_posts(&compose_sys_bench)->entries[0].state;
}

static uint32_t compose_sys_posts(void) {
    return posting_bench_posts(&compose_sys_bench)->count;
}

static void compose_sys_accept(ctest_t *test, const char *args) {
    CHECK(test, compose_sys_tool(test, COMPOSE_SYS_TOOL, args));
    CHECK_EQ_U64(test, posting_bench_count_kind(&compose_sys_bench, EDITORIAL_POST_DRAFTED), 1);
    CHECK_EQ_U64(test, posting_bench_count_kind(&compose_sys_bench, EDITORIAL_POSTING_AUDITED), 1);
    CHECK_EQ_U64(test, posting_bench_count_kind(&compose_sys_bench, EDITORIAL_POSTING_ANSWERED), 0);
    CHECK(test, strstr(compose_sys_reply, "revision: 1\n") != NULL);
    CHECK(test, compose_sys_field("post: ", compose_sys_post, 32));
}

static void compose_sys_repeat(ctest_t *test) {
    static const char words[] = "Refused: a post with this key exists; edit it instead.\n";
    uint32_t posts = compose_sys_posts();
    CHECK(test, !compose_sys_tool(test, COMPOSE_SYS_TOOL, COMPOSE_SYS_OTHER));
    CHECK(test, strstr(compose_sys_reply, words) != NULL);
    CHECK(test, strstr(compose_sys_reply, compose_sys_post) != NULL);
    CHECK(test, strstr(compose_sys_reply, "second text") == NULL);
    CHECK_EQ_U64(test, posting_bench_count_kind(&compose_sys_bench, EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_U64(test, compose_sys_posts(), posts);
}

static void compose_sys_approve_shown(ctest_t *test) {
    (void)snprintf(compose_sys_args, sizeof compose_sys_args, "{\"post_id\":\"%s\"}", compose_sys_post);
    CHECK(test, compose_sys_tool(test, POSTING_TOOL_SHOW, compose_sys_args));
    CHECK(test, compose_sys_field("content_hash: ", compose_sys_hash, 64));
    (void)snprintf(compose_sys_args, sizeof compose_sys_args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                   compose_sys_post, compose_sys_hash);
    CHECK(test, compose_sys_tool(test, POSTING_TOOL_APPROVE, compose_sys_args));
}

static void compose_sys_schedule(ctest_t *test) {
    int64_t due_utc = POSTING_BENCH_START_UTC + (int64_t)compose_sys_bench.tick_at_s + 50;
    (void)snprintf(compose_sys_args, sizeof compose_sys_args, "{\"post_id\":\"%s\",\"due_utc\":%lld}", compose_sys_post,
                   (long long)due_utc);
    CHECK(test, compose_sys_tool(test, POSTING_TOOL_SCHEDULE, compose_sys_args));
}

static void compose_sys_run_ticks(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_kind(&compose_sys_bench, EDITORIAL_CLOCK_TICK, 100u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&compose_sys_bench, 1u), EVSTEP_DONE);
    e2e_drain_editorial(&compose_sys_bench, 3u);
    CHECK_EQ_I64(test, e2e_tick_channels(&compose_sys_bench, 1u), EVSTEP_DONE);
}

static void t_compose_system_one_send_with_the_text(ctest_t *test) {
    compose_sys_setup(test);
    compose_sys_accept(test, COMPOSE_SYS_ARGS);
    CHECK_EQ_U64(test, compose_sys_state(), EDITORIAL_POST_DRAFT);
    compose_sys_approve_shown(test);
    CHECK_EQ_U64(test, compose_sys_state(), EDITORIAL_POST_APPROVED_STATE);
    compose_sys_schedule(test);
    compose_sys_run_ticks(test);
    CHECK_EQ_U64(test, compose_sys_sends(), 0);
    CHECK_EQ_I64(test, e2e_set_switch(&compose_sys_bench, 1u, 1u), EVSTEP_DONE);
    compose_sys_run_ticks(test);
    CHECK_EQ_U64(test, compose_sys_sends(), 1);
    CHECK(test, e2e_area_has_request_text(&compose_sys_bench, "Round-up of the week"));
    CHECK(test, e2e_area_has_request_text(&compose_sys_bench, "-1009998887776"));
    compose_sys_repeat(test);
    compose_sys_run_ticks(test);
    CHECK_EQ_U64(test, compose_sys_sends(), 1);
    CHECK(test, !e2e_area_has_request_text(&compose_sys_bench, "A second text"));
}

static void t_compose_system_the_key_stays_used_at_every_stage(ctest_t *test) {
    e2e_answer_spec live = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = COMPOSE_SYS_LIVE};
    compose_sys_setup(test);
    CHECK_EQ_I64(test, e2e_set_switch(&compose_sys_bench, 1u, 1u), EVSTEP_DONE);
    compose_sys_accept(test, COMPOSE_SYS_ARGS);
    compose_sys_repeat(test);
    compose_sys_approve_shown(test);
    compose_sys_repeat(test);
    compose_sys_schedule(test);
    compose_sys_repeat(test);
    compose_sys_run_ticks(test);
    CHECK_EQ_U64(test, compose_sys_sends(), 1);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&compose_sys_bench, &live), EVSTEP_DONE);
    compose_sys_run_ticks(test);
    compose_sys_repeat(test);
    CHECK(test, posting_bench_restart(&compose_sys_bench));
    compose_sys_starts = 3u;
    compose_sys_repeat(test);
    compose_sys_run_ticks(test);
    CHECK_EQ_U64(test, compose_sys_posts(), 1);
    CHECK_EQ_U64(test, compose_sys_sends(), 1);
}

static void t_compose_system_a_route_without_kinds_drafts_no_event(ctest_t *test) {
    compose_sys_setup(test);
    CHECK_EQ_I64(test, compose_sys_route(3u, 0u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, compose_sys_event(1u), EVSTEP_DONE);
    e2e_drain_editorial(&compose_sys_bench, 3u);
    CHECK_EQ_U64(test, compose_sys_posts(), 0);
    compose_sys_accept(test, COMPOSE_SYS_ARGS);
    CHECK_EQ_U64(test, compose_sys_posts(), 1);
    compose_sys_approve_shown(test);
    compose_sys_schedule(test);
    CHECK_EQ_I64(test, e2e_set_switch(&compose_sys_bench, 1u, 1u), EVSTEP_DONE);
    compose_sys_run_ticks(test);
    CHECK_EQ_U64(test, compose_sys_sends(), 1);
    CHECK_EQ_U64(test, compose_sys_posts(), 1);
}

static void compose_sys_route_ids(ctest_t *test, uint16_t route_id, const char *value) {
    static unsigned char room[sizeof(editorial_route_ids_set) + 32u];
    editorial_route_ids_set req;
    size_t length = strlen(value);
    memset(&req, 0, sizeof req);
    req.route_id = route_id;
    req.channel = 1u;
    req.id_count = 1u;
    req.kinds[0] = 1u;
    req.len_0 = (uint8_t)length;
    memcpy(room, &req, sizeof req);
    memcpy(room + sizeof req, value, length);
    CHECK_EQ_I64(test, posting_bench_step(&compose_sys_bench, EDITORIAL_ROUTE_IDS_SET, room,
                                          (uint32_t)(sizeof req + length)), EVSTEP_DONE);
}

static void compose_sys_send(ctest_t *test, const char *args) {
    compose_sys_accept(test, args);
    compose_sys_approve_shown(test);
    compose_sys_schedule(test);
    compose_sys_run_ticks(test);
}

static void t_compose_system_a_matching_route_names_the_destination(ctest_t *test) {
    compose_sys_setup(test);
    CHECK_EQ_I64(test, e2e_set_switch(&compose_sys_bench, 1u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, compose_sys_route(7u, 1u, 1u), EVSTEP_DONE);
    compose_sys_route_ids(test, 7u, "-1002223334445");
    compose_sys_send(test, COMPOSE_SYS_ARGS);
    CHECK_EQ_U64(test, compose_sys_sends(), 1);
    CHECK(test, e2e_area_has_request_text(&compose_sys_bench, "-1002223334445"));
    CHECK(test, !e2e_area_has_request_text(&compose_sys_bench, "-1009998887776"));
    compose_sys_setup(test);
    CHECK_EQ_I64(test, e2e_set_switch(&compose_sys_bench, 1u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, compose_sys_route(7u, 1u, 1u), EVSTEP_DONE);
    compose_sys_accept(test, COMPOSE_SYS_BRAND_2);
    compose_sys_approve_shown(test);
    compose_sys_route_ids(test, 7u, "-1002223334445");
    compose_sys_schedule(test);
    compose_sys_run_ticks(test);
    CHECK_EQ_U64(test, compose_sys_sends(), 1);
    CHECK(test, e2e_area_has_request_text(&compose_sys_bench, "-1009998887776"));
    CHECK(test, !e2e_area_has_request_text(&compose_sys_bench, "-1002223334445"));
}

static void t_compose_system_settings_and_events_keep_the_draft(ctest_t *test) {
    compose_sys_setup(test);
    compose_sys_accept(test, COMPOSE_SYS_ARGS);
    CHECK_EQ_I64(test, compose_sys_route(3u, 1u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, compose_sys_event(1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, compose_sys_event(2u), EVSTEP_DONE);
    CHECK_EQ_I64(test, compose_sys_channel(1u), EVSTEP_DONE);
    e2e_drain_editorial(&compose_sys_bench, 3u);
    CHECK_EQ_U64(test, compose_sys_posts(), 3);
    CHECK_EQ_U64(test, compose_sys_state(), EDITORIAL_POST_DRAFT);
    CHECK_EQ_U64(test, posting_bench_posts(&compose_sys_bench)->entries[0].revision, 1);
}

static void compose_sys_stale_is_shown(ctest_t *test) {
    CHECK(test, compose_sys_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, strstr(compose_sys_reply, compose_sys_post) != NULL);
    CHECK(test, strstr(compose_sys_reply, " state=stale ") != NULL);
    CHECK(test, strstr(compose_sys_reply, " action=edit channel=chan date=2027-01-16 08:00Z title=(written by a person)\n") != NULL);
    (void)snprintf(compose_sys_args, sizeof compose_sys_args, "{\"post_id\":\"%s\"}", compose_sys_post);
    CHECK(test, compose_sys_tool(test, POSTING_TOOL_SHOW, compose_sys_args));
    CHECK(test, strstr(compose_sys_reply, "state: stale\n") != NULL);
    CHECK(test, compose_sys_field("content_hash: ", compose_sys_hash, 64));
    (void)snprintf(compose_sys_args, sizeof compose_sys_args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                   compose_sys_post, compose_sys_hash);
    CHECK(test, !compose_sys_tool(test, POSTING_TOOL_APPROVE, compose_sys_args));
    CHECK_EQ_STR(test, compose_sys_reply,
                 "Refused: this draft is stale; use edit to make a new revision, then approve that one.\n");
    CHECK_EQ_U64(test, compose_sys_state(), EDITORIAL_POST_STALE_STATE);
}

static void t_compose_system_disabling_a_route_makes_the_draft_stale(ctest_t *test) {
    compose_sys_setup(test);
    CHECK_EQ_I64(test, compose_sys_route(3u, 1u, 1u), EVSTEP_DONE);
    compose_sys_accept(test, COMPOSE_SYS_ARGS);
    CHECK_EQ_I64(test, compose_sys_route(3u, 1u, 0u), EVSTEP_DONE);
    CHECK_EQ_U64(test, compose_sys_state(), EDITORIAL_POST_STALE_STATE);
    compose_sys_stale_is_shown(test);
    compose_sys_repeat(test);
    (void)snprintf(compose_sys_args, sizeof compose_sys_args, "{\"post_id\":\"%s\",\"text\":\"Round-up again\"}",
                   compose_sys_post);
    CHECK(test, compose_sys_tool(test, POSTING_TOOL_EDIT, compose_sys_args));
    CHECK_EQ_U64(test, compose_sys_state(), EDITORIAL_POST_DRAFT);
    compose_sys_approve_shown(test);
    CHECK_EQ_I64(test, compose_sys_route(3u, 1u, 0u), EVSTEP_DONE);
    CHECK_EQ_U64(test, compose_sys_state(), EDITORIAL_POST_APPROVED_STATE);
}

static const char COMPOSE_SYS_NAMES[] =
    " channel=chan date=2027-01-16 08:00Z title=(written by a person)\n";

static void compose_sys_check_lists(ctest_t *test, const char *event_hex) {
    CHECK(test, compose_sys_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, strstr(compose_sys_reply, COMPOSE_SYS_NAMES) != NULL);
    (void)snprintf(compose_sys_args, sizeof compose_sys_args, "{\"event_id\":\"%s\"}", event_hex);
    CHECK(test, compose_sys_tool(test, POSTING_TOOL_WHERE, compose_sys_args));
    CHECK(test, strstr(compose_sys_reply, COMPOSE_SYS_NAMES) != NULL);
}

static void compose_sys_check_show(ctest_t *test, char *event_hex) {
    (void)snprintf(compose_sys_args, sizeof compose_sys_args, "{\"post_id\":\"%s\"}", compose_sys_post);
    CHECK(test, compose_sys_tool(test, POSTING_TOOL_SHOW, compose_sys_args));
    CHECK(test, strstr(compose_sys_reply,
                       "\ntitle: (written by a person)\ndate: 2027-01-16 08:00Z\nchannel_name: chan\ntext_blob: ") != NULL);
    CHECK(test, compose_sys_field("event: ", event_hex, 32));
}

static void t_compose_system_lists_name_a_composed_post(ctest_t *test) {
    char event_hex[33] = {0};
    e2e_answer_spec refused = {.status = 401u, .outcome = 0u, .exchanged = 1u,
                               .body = "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}"};
    compose_sys_setup(test);
    CHECK_EQ_I64(test, e2e_set_switch(&compose_sys_bench, 1u, 1u), EVSTEP_DONE);
    compose_sys_accept(test, COMPOSE_SYS_ARGS);
    compose_sys_check_show(test, event_hex);
    compose_sys_check_lists(test, event_hex);
    compose_sys_approve_shown(test);
    compose_sys_schedule(test);
    compose_sys_run_ticks(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&compose_sys_bench, &refused), EVSTEP_DONE);
    compose_sys_run_ticks(test);
    compose_sys_check_lists(test, event_hex);
    CHECK(test, compose_sys_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, strstr(compose_sys_reply, " channel_name=chan date=2027-01-16 08:00Z title=(written by a person)\n") != NULL);
}

static const char COMPOSE_SYS_PICTURED[] =
    "{\"key\":\"week-41\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":1800086400,\"text\":\"Round-up of the week\","
    "\"image_url\":\"https://media.example.test/poster/week-41.jpg\"}";

static void compose_sys_pictured(ctest_t *test) {
    compose_sys_setup(test);
    CHECK_EQ_I64(test, e2e_set_image_base(&compose_sys_bench, "https://media.example.test/poster"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&compose_sys_bench, 1u, 1u), EVSTEP_DONE);
    compose_sys_accept(test, COMPOSE_SYS_PICTURED);
    CHECK(test, strstr(compose_sys_reply, "picture: https://media.example.test/poster/week-41.jpg\n") != NULL);
    compose_sys_approve_shown(test);
    compose_sys_schedule(test);
}

static bool compose_sys_replace(ctest_t *test, const char *address) {
    (void)snprintf(compose_sys_args, sizeof compose_sys_args, "{\"post_id\":\"%s\",\"image_url\":\"%s\"}",
                   compose_sys_post, address);
    return compose_sys_tool(test, COMPOSE_SYS_TOOL, compose_sys_args);
}

static void t_compose_system_picture_goes_with_the_caption_once(ctest_t *test) {
    compose_sys_pictured(test);
    compose_sys_run_ticks(test);
    CHECK_EQ_U64(test, compose_sys_sends(), 1);
    CHECK(test, e2e_area_has_request_text(&compose_sys_bench, "\"photo\":\"https://media.example.test/poster/week-41.jpg\""));
    CHECK(test, e2e_area_has_request_text(&compose_sys_bench, "\"caption\":\"Round-up of the week\""));
}

static void compose_sys_approve_new_picture(ctest_t *test) {
    (void)snprintf(compose_sys_args, sizeof compose_sys_args, "{\"post_id\":\"%s\",\"text\":\"Round-up of the week\"}",
                   compose_sys_post);
    CHECK(test, compose_sys_tool(test, POSTING_TOOL_EDIT, compose_sys_args));
    compose_sys_approve_shown(test);
    compose_sys_schedule(test);
    compose_sys_run_ticks(test);
}

static void t_compose_system_replaced_picture_waits_for_a_new_approval(ctest_t *test) {
    compose_sys_pictured(test);
    CHECK(test, compose_sys_replace(test, "https://media.example.test/poster/week-41b.jpg"));
    CHECK(test, strstr(compose_sys_reply, "the old approval no longer holds, so nothing will be sent") != NULL);
    CHECK_EQ_U64(test, compose_sys_state(), EDITORIAL_POST_STALE_STATE);
    compose_sys_run_ticks(test);
    CHECK_EQ_U64(test, compose_sys_sends(), 0);
    compose_sys_approve_new_picture(test);
    CHECK_EQ_U64(test, compose_sys_sends(), 1);
    CHECK(test, e2e_area_has_request_text(&compose_sys_bench, "week-41b.jpg"));
    CHECK(test, !e2e_area_has_request_text(&compose_sys_bench, "week-41.jpg"));
}

static void compose_sys_left_alone(ctest_t *test, const char *words) {
    CHECK(test, !compose_sys_replace(test, "https://media.example.test/poster/week-41b.jpg"));
    CHECK(test, strstr(compose_sys_reply, words) != NULL);
    CHECK_EQ_U64(test, posting_bench_count_kind(&compose_sys_bench, EDITORIAL_POST_IMAGES_SET), 0);
    CHECK_EQ_U64(test, posting_bench_count_kind(&compose_sys_bench, EDITORIAL_POST_STALE), 0);
}

static void t_compose_system_a_post_on_its_way_keeps_its_picture(ctest_t *test) {
    e2e_answer_spec live = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = COMPOSE_SYS_LIVE};
    compose_sys_pictured(test);
    compose_sys_run_ticks(test);
    CHECK_EQ_U64(test, compose_sys_sends(), 1);
    compose_sys_left_alone(test, "Nothing was changed: this post is being sent or may already be out;");
    CHECK_EQ_I64(test, e2e_answer_latest_go(&compose_sys_bench, &live), EVSTEP_DONE);
    compose_sys_run_ticks(test);
    compose_sys_left_alone(test, "Nothing was changed: this post is already live,");
}

static const char COMPOSE_SYS_VIBER[] =
    "{\"key\":\"week-41\",\"channel\":2,\"lang\":\"en\",\"brand\":1,\"start_utc\":1800086400,\"text\":\"Round-up for the group\","
    "\"image_url\":\"https://media.example.test/poster/week-41.jpg\"}";
static const char COMPOSE_SYS_VIBER_OTHER[] =
    "{\"key\":\"week-41\",\"channel\":2,\"lang\":\"en\",\"brand\":1,\"start_utc\":1800086400,\"text\":\"Round-up for the group\","
    "\"image_url\":\"https://media.example.test/poster/week-41b.jpg\"}";

static void compose_sys_second_channel(ctest_t *test) {
    e2e_chan_spec channel = {.channel = 2u, .mode = 1u, .outcome_class = 2u, .service = 2u};
    unsigned char payload[sizeof(editorial_channel_set) + 5u];
    editorial_channel_set req = {.channel = 2u, .mode = 1u, .enabled = 1u, .lang_count = 1u, .name_bytes = 5u};
    memcpy(payload, &req, sizeof req);
    memcpy(payload + sizeof req, "group", 5u);
    CHECK_EQ_I64(test, e2e_set_channel(&compose_sys_bench, &channel), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&compose_sys_bench, EDITORIAL_CHANNEL_SET, payload, sizeof payload), EVSTEP_DONE);
}

static void compose_sys_first_of_two(ctest_t *test) {
    compose_sys_setup(test);
    compose_sys_second_channel(test);
    CHECK_EQ_I64(test, e2e_set_image_base(&compose_sys_bench, "https://media.example.test/poster"), EVSTEP_DONE);
    compose_sys_accept(test, COMPOSE_SYS_PICTURED);
    compose_sys_approve_shown(test);
}

static void t_compose_system_a_used_key_with_another_picture_is_refused(ctest_t *test) {
    compose_sys_first_of_two(test);
    CHECK(test, !compose_sys_tool(test, COMPOSE_SYS_TOOL, COMPOSE_SYS_VIBER_OTHER));
    CHECK(test, strstr(compose_sys_reply, "Refused: the post below already uses another picture under this key;") != NULL);
    CHECK(test, strstr(compose_sys_reply, compose_sys_post) != NULL);
    CHECK_EQ_U64(test, posting_bench_count_kind(&compose_sys_bench, EDITORIAL_POST_IMAGES_SET), 0);
    CHECK_EQ_U64(test, compose_sys_posts(), 1);
    CHECK_EQ_U64(test, compose_sys_state(), EDITORIAL_POST_APPROVED_STATE);
}

static void t_compose_system_a_used_key_with_the_same_picture_is_fine(ctest_t *test) {
    compose_sys_first_of_two(test);
    CHECK(test, compose_sys_tool(test, COMPOSE_SYS_TOOL, COMPOSE_SYS_VIBER));
    CHECK_EQ_U64(test, compose_sys_posts(), 2);
    CHECK_EQ_U64(test, compose_sys_state(), EDITORIAL_POST_APPROVED_STATE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&compose_sys_bench, EDITORIAL_POST_STALE), 0);
}

static void t_compose_system_replacing_a_shared_picture_names_both_posts(ctest_t *test) {
    char second[33];
    compose_sys_first_of_two(test);
    CHECK(test, compose_sys_tool(test, COMPOSE_SYS_TOOL, COMPOSE_SYS_VIBER));
    CHECK(test, compose_sys_field("post: ", second, 32));
    CHECK(test, compose_sys_replace(test, "https://media.example.test/poster/week-41b.jpg"));
    CHECK(test, strstr(compose_sys_reply, "The picture is replaced. It is used by 2 posts:\n") != NULL);
    CHECK(test, strstr(compose_sys_reply, compose_sys_post) != NULL);
    CHECK(test, strstr(compose_sys_reply, second) != NULL);
    CHECK(test, strstr(compose_sys_reply, " channel=chan lang=en: was approved, will not be sent;") != NULL);
    CHECK(test, strstr(compose_sys_reply, " channel=group lang=en: draft; show it and approve it") != NULL);
    CHECK_EQ_U64(test, compose_sys_state(), EDITORIAL_POST_STALE_STATE);
}

CTEST_SUITE("posting_compose_system",
            {"one_send_with_the_text", t_compose_system_one_send_with_the_text},
            {"the_key_stays_used_at_every_stage", t_compose_system_the_key_stays_used_at_every_stage},
            {"a_route_without_kinds_drafts_no_event", t_compose_system_a_route_without_kinds_drafts_no_event},
            {"a_matching_route_names_the_destination", t_compose_system_a_matching_route_names_the_destination},
            {"settings_and_events_keep_the_draft", t_compose_system_settings_and_events_keep_the_draft},
            {"disabling_a_route_makes_the_draft_stale", t_compose_system_disabling_a_route_makes_the_draft_stale},
            {"lists_name_a_composed_post", t_compose_system_lists_name_a_composed_post},
            {"picture_goes_with_the_caption_once", t_compose_system_picture_goes_with_the_caption_once},
            {"replaced_picture_waits_for_a_new_approval", t_compose_system_replaced_picture_waits_for_a_new_approval},
            {"a_post_on_its_way_keeps_its_picture", t_compose_system_a_post_on_its_way_keeps_its_picture},
            {"a_used_key_with_another_picture_is_refused", t_compose_system_a_used_key_with_another_picture_is_refused},
            {"a_used_key_with_the_same_picture_is_fine", t_compose_system_a_used_key_with_the_same_picture_is_fine},
            {"replacing_a_shared_picture_names_both_posts", t_compose_system_replacing_a_shared_picture_names_both_posts})
