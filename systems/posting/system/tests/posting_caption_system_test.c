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

enum { CAPTION_SYS_PERSON = 20, CAPTION_SYS_COMPOSE = 22, CAPTION_SYS_ARGS_MAX = 6000 };

static posting_bench caption_sys_bench;
static unsigned char caption_sys_call[CALL_REQUEST_BYTES + CAPTION_SYS_ARGS_MAX];
static char caption_sys_args[CAPTION_SYS_ARGS_MAX];
static char caption_sys_text[CAPTION_SYS_ARGS_MAX - 400];
static char caption_sys_reply[2048];
static char caption_sys_post[33];
static char caption_sys_hash[65];

static bool caption_sys_error(void) {
    const posting_bench_record *record = posting_bench_first_kind(&caption_sys_bench, EDITORIAL_CALL_REPLY);
    call_reply reply;
    core_buf_t text;
    if (record == NULL || record->head.len < sizeof reply) return true;
    memcpy(&reply, record->payload, sizeof reply);
    if (!core_buf_init(&text, caption_sys_reply, sizeof caption_sys_reply - 1u)) return true;
    if (rows_render(record->payload + sizeof reply, record->head.len - CALL_REPLY_BYTES, &text) != ROWS_RENDERED) return true;
    caption_sys_reply[text.len] = '\0';
    return reply.is_error != 0;
}

static bool caption_sys_tool(ctest_t *test, uint16_t tool, const char *args) {
    call_request request;
    size_t args_len = strlen(args);
    memset(caption_sys_reply, 0, sizeof caption_sys_reply);
    memset(&request, 0, sizeof request);
    request.ticket = (call_ticket){.conn = 9000u, .person = CAPTION_SYS_PERSON, .tool = tool, .caller = 1u};
    request.starts = 1u;
    request.address = (call_address){.system = 1u, .slot = EDITORIAL_SCOPE};
    request.args_bytes = (uint32_t)args_len;
    memcpy(caption_sys_call, &request, sizeof request);
    memcpy(caption_sys_call + sizeof request, args, args_len);
    CHECK_EQ_I64(test, posting_bench_routed(&caption_sys_bench, POSTING_FOREIGN_CALL_REQUEST_7, caption_sys_call,
                                            (uint32_t)(sizeof request + args_len)), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&caption_sys_bench, EDITORIAL_CALL_REPLY), 1);
    if (caption_sys_error()) return false;
    CHECK(test, posting_args_kit_served(EDITORIAL_SCOPE, tool, args));
    return true;
}

static void caption_sys_field(ctest_t *test, const char *name, char *out, size_t width) {
    const char *found = strstr(caption_sys_reply, name);
    CHECK(test, found != NULL && strlen(found) >= strlen(name) + width);
    if (found == NULL) return;
    memcpy(out, found + strlen(name), width);
    out[width] = '\0';
}

static void caption_sys_channel(ctest_t *test, uint8_t channel, uint8_t service, uint32_t caption) {
    static unsigned char room[sizeof(editorial_channel_desc) + 5u];
    editorial_channel_desc desc = {
        .text_max_chars = 768u, .caption_max_chars = caption, .image_max_bytes = 1048576u, .sched_max_s = 86400u,
        .media_formats = EDITORIAL_MEDIA_JPEG, .image_max = 1u, .channel = channel, .mode = 1u, .outcome_class = 2u,
        .service = service, .enabled = 1u, .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS, .lang_count = 1u,
        .langs = {'e', 'n'}, .name_bytes = 5u};
    editorial_channel_set set = {.channel = channel, .mode = 1u, .enabled = 1u, .lang_count = 1u, .name_bytes = 5u};
    memcpy(room, &desc, sizeof desc);
    memcpy(room + sizeof desc, "group", 5u);
    CHECK_EQ_I64(test, posting_bench_step(&caption_sys_bench, EDITORIAL_CHANNEL_DESC, room, sizeof desc + 5u),
                 EVSTEP_DONE);
    memcpy(room, &set, sizeof set);
    memcpy(room + sizeof set, "group", 5u);
    CHECK_EQ_I64(test, posting_bench_step(&caption_sys_bench, EDITORIAL_CHANNEL_SET, room, sizeof set + 5u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&caption_sys_bench, channel, 1u), EVSTEP_DONE);
}

static void caption_sys_setup(ctest_t *test) {
    editorial_posting_editor_set editor = {.person = CAPTION_SYS_PERSON, .role = 2u};
    editorial_posting_approver_set approver = {.person = CAPTION_SYS_PERSON, .enabled = 1u};
    ev_started started = {.starts = 1u};
    posting_bench *bench = &caption_sys_bench;
    CHECK(test, e2e_open(bench));
    CHECK_EQ_I64(test, posting_bench_step(bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(bench, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(bench, EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_image_base(bench, "https://media.example.test/poster"), EVSTEP_DONE);
}

static void caption_sys_repeat(const char *piece, uint32_t count) {
    size_t width = strlen(piece);
    for (uint32_t index = 0; index < count; index++) memcpy(caption_sys_text + (size_t)index * width, piece, width);
    caption_sys_text[(size_t)count * width] = '\0';
}

static bool caption_sys_compose(ctest_t *test, uint8_t channel, const char *file) {
    (void)snprintf(caption_sys_args, sizeof caption_sys_args,
                   "{\"key\":\"week-41\",\"channel\":%u,\"lang\":\"en\",\"brand\":1,\"start_utc\":1800086400,\"text\":\"%s\","
                   "\"image_url\":\"https://media.example.test/poster/%s\"}",
                   (unsigned)channel, caption_sys_text, file);
    return caption_sys_tool(test, CAPTION_SYS_COMPOSE, caption_sys_args);
}

static bool caption_sys_edit(ctest_t *test) {
    (void)snprintf(caption_sys_args, sizeof caption_sys_args, "{\"post_id\":\"%s\",\"text\":\"%s\"}", caption_sys_post,
                   caption_sys_text);
    return caption_sys_tool(test, POSTING_TOOL_EDIT, caption_sys_args);
}

static bool caption_sys_approve(ctest_t *test) {
    (void)snprintf(caption_sys_args, sizeof caption_sys_args, "{\"post_id\":\"%s\"}", caption_sys_post);
    CHECK(test, caption_sys_tool(test, POSTING_TOOL_SHOW, caption_sys_args));
    caption_sys_field(test, "content_hash: ", caption_sys_hash, 64);
    (void)snprintf(caption_sys_args, sizeof caption_sys_args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                   caption_sys_post, caption_sys_hash);
    return caption_sys_tool(test, POSTING_TOOL_APPROVE, caption_sys_args);
}

static const posts_entry *caption_sys_held(void) {
    return &posting_bench_posts(&caption_sys_bench)->entries[0];
}

static void caption_sys_telegram(ctest_t *test) {
    caption_sys_setup(test);
    caption_sys_channel(test, 1u, 1u, 100u);
    caption_sys_repeat("\xF0\x9F\x8E\x89", 50u);
    CHECK(test, caption_sys_compose(test, 1u, "week-41.jpg"));
    caption_sys_field(test, "post: ", caption_sys_post, 32);
}

static void t_caption_edit_over_the_limit_keeps_the_post(ctest_t *test) {
    caption_sys_telegram(test);
    caption_sys_repeat("\xF0\x9F\x8E\x89", 53u);
    CHECK(test, !caption_sys_edit(test));
    CHECK_EQ_STR(test, caption_sys_reply,
                 "Refused: the text has 106 characters, 6 over the 100 this channel allows with a picture (768 without), "
                 "so shorten it.\n");
    CHECK_EQ_U64(test, caption_sys_held()->revision, 1);
    CHECK_EQ_U64(test, caption_sys_held()->text_bytes, 200);
    caption_sys_repeat("a", 100u);
    CHECK(test, caption_sys_edit(test));
    CHECK_EQ_U64(test, caption_sys_held()->revision, 2);
    CHECK(test, caption_sys_approve(test));
}

static void t_caption_compose_on_viber_takes_the_limit_of_its_descriptor(ctest_t *test) {
    caption_sys_setup(test);
    caption_sys_channel(test, 2u, 2u, 300u);
    caption_sys_repeat("\xF0\x9F\x8E\x89", 301u);
    CHECK(test, !caption_sys_compose(test, 2u, "week-41.jpg"));
    CHECK_EQ_STR(test, caption_sys_reply,
                 "Refused: the text has 301 characters, 1 over the 300 this channel allows with a picture (768 without), "
                 "so shorten the text or leave out the picture.\n");
    CHECK_EQ_U64(test, posting_bench_posts(&caption_sys_bench)->count, 0);
    caption_sys_repeat("\xF0\x9F\x8E\x89", 300u);
    CHECK(test, caption_sys_compose(test, 2u, "week-41.jpg"));
}

static void caption_sys_send(ctest_t *test) {
    int64_t due_utc = POSTING_BENCH_START_UTC + (int64_t)caption_sys_bench.tick_at_s + 50;
    (void)snprintf(caption_sys_args, sizeof caption_sys_args, "{\"post_id\":\"%s\",\"due_utc\":%lld}", caption_sys_post,
                   (long long)due_utc);
    CHECK(test, caption_sys_tool(test, POSTING_TOOL_SCHEDULE, caption_sys_args));
    CHECK_EQ_I64(test, e2e_tick_kind(&caption_sys_bench, EDITORIAL_CLOCK_TICK, 100u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&caption_sys_bench, 1u), EVSTEP_DONE);
    e2e_drain_editorial(&caption_sys_bench, 3u);
    CHECK_EQ_I64(test, e2e_tick_channels(&caption_sys_bench, 1u), EVSTEP_DONE);
}

static void t_caption_picture_post_on_viber_is_sent_once(ctest_t *test) {
    caption_sys_setup(test);
    caption_sys_channel(test, 2u, 2u, 300u);
    CHECK_EQ_I64(test, e2e_set_route_id(&caption_sys_bench, 2u, 5u, "viber-member-01"), EVSTEP_DONE);
    caption_sys_repeat("Round-up for the group", 1u);
    CHECK(test, caption_sys_compose(test, 2u, "week-41.jpg"));
    caption_sys_field(test, "post: ", caption_sys_post, 32);
    CHECK(test, caption_sys_approve(test));
    caption_sys_send(test);
    CHECK_EQ_U64(test, e2e_area_count_kind(&caption_sys_bench, CHANNELS_OUTCALL_REQUEST_HEADERS), 1);
    CHECK(test, e2e_area_has_request_text(&caption_sys_bench,
                                          "\"media\":\"https://media.example.test/poster/week-41.jpg\""));
    CHECK(test, e2e_area_has_request_text(&caption_sys_bench, "\"text\":\"Round-up for the group\""));
}

static void t_caption_approve_names_compose_for_a_picture_it_cannot_use(ctest_t *test) {
    caption_sys_telegram(test);
    CHECK_EQ_I64(test, e2e_set_image_base(&caption_sys_bench, "https://media.example.test/new"), EVSTEP_DONE);
    CHECK(test, !caption_sys_approve(test));
    CHECK(test, strstr(caption_sys_reply,
                       "Not approved: a picture has no address under the picture base, so the post would go out without it. "
                       "Give another picture with compose, using only post_id and image_url, then do what its answer says.")
                    != NULL);
    (void)snprintf(caption_sys_args, sizeof caption_sys_args,
                   "{\"post_id\":\"%s\",\"image_url\":\"https://media.example.test/new/week-41.jpg\"}", caption_sys_post);
    CHECK(test, caption_sys_tool(test, CAPTION_SYS_COMPOSE, caption_sys_args));
    CHECK(test, caption_sys_approve(test));
}

CTEST_SUITE("posting_caption_system",
            {"edit_over_the_limit_keeps_the_post", t_caption_edit_over_the_limit_keeps_the_post},
            {"compose_on_viber_takes_the_limit_of_its_descriptor",
             t_caption_compose_on_viber_takes_the_limit_of_its_descriptor},
            {"picture_post_on_viber_is_sent_once", t_caption_picture_post_on_viber_is_sent_once},
            {"approve_names_compose_for_a_picture_it_cannot_use",
             t_caption_approve_names_compose_for_a_picture_it_cannot_use})
