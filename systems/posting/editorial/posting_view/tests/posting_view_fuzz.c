#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jw/jw.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static posting_view_bench view_fuzz_bench;
static bool view_fuzz_ready;
static posting_view_order view_fuzz_order;
static posting_parts view_fuzz_parts;
static char view_fuzz_with_room[2048];
static char view_fuzz_plain_room[2048];

static void view_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void view_fuzz_check_spans(const posting_view_buf *buf) {
    const posting_parts *parts = buf->parts;
    for (uint32_t first = 1u; first < POSTING_PARTS; first++) {
        posting_part_span span = parts->spans[first];
        core_str_t text = posting_view_buf_part_of(buf, (posting_part)first);
        if (buf->overflow) {
            view_fuzz_require(text.len == 0u);
            continue;
        }
        if (span.start == 0u && span.end == 0u) continue;
        view_fuzz_require(span.start <= span.end && span.end <= buf->used);
        view_fuzz_require(text.len == (size_t)(span.end - span.start));
        for (uint32_t second = first + 1u; second < POSTING_PARTS; second++) {
            posting_part_span other = parts->spans[second];
            if (other.start == 0u && other.end == 0u) continue;
            view_fuzz_require(span.end <= other.start || other.end <= span.start);
        }
    }
}

static posting_view_facts view_fuzz_wait_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(),
                                .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(),
                                .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(),
                                .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(),
                                .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(),
                                .order = &view_fuzz_order,
                                .now_utc = POSTING_VIEW_BENCH_BASE_US / 1000000};
}

static void view_fuzz_check_wait_row(const uint8_t *data) {
    posting_view_facts facts = view_fuzz_wait_facts();
    posting_order_key item = {.kind = (uint8_t)(data[36] % 3u), .slot = 0u};
    posting_when_plan plan = {.kind = (uint8_t)(data[37] % 5u),
                              .has_whole_week = (uint8_t)(data[38] & 1u),
                              .leaves = {.year = 2027u, .month = 1u, .day = 20u, .hour = 9u, .minute = 0u},
                              .whole_week = {.year = 2027u, .month = 1u, .day = 19u, .hour = 9u, .minute = 0u}};
    size_t cap = 16u + (size_t)(data[39] % (sizeof view_fuzz_with_room - 16u));
    posting_view_buf with_buf = {.data = view_fuzz_with_room, .cap = cap, .parts = &view_fuzz_parts};
    posting_view_buf plain_buf = {.data = view_fuzz_plain_room, .cap = cap};
    memset(&view_fuzz_parts, 0, sizeof view_fuzz_parts);
    memset(&view_fuzz_order, 0, sizeof view_fuzz_order);
    if (item.kind == POSTING_VIEW_ROW_PUB && (facts.pubs->count == 0u || facts.pubs->records[0].channel == 0u ||
                                              facts.pubs->records[0].channel > EDITORIAL_CHANNELS_MAX)) return;
    if (item.kind != POSTING_VIEW_ROW_PUB && (facts.posts->count == 0u || facts.posts->entries[0].channel == 0u ||
                                              facts.posts->entries[0].channel > EDITORIAL_CHANNELS_MAX)) return;
    posting_view_fill_wait_row(&facts, &item, &plan, &with_buf);
    posting_view_fill_wait_row(&facts, &item, &plan, &plain_buf);
    view_fuzz_require(with_buf.overflow == plain_buf.overflow && with_buf.used == plain_buf.used);
    view_fuzz_require(memcmp(view_fuzz_with_room, view_fuzz_plain_room, with_buf.used) == 0);
    view_fuzz_check_spans(&with_buf);
}

static void view_fuzz_seed_text(uint32_t idx, const uint8_t *data, size_t size) {
    posts_state *posts = posting_view_bench_posts();
    for (uint32_t place = 0; place < EDITORIAL_TEXT_MAX; place++) {
        uint8_t byte = data[place % size];
        memcpy(&posts->texts[idx][place], &byte, 1u);
    }
}

static void view_fuzz_seed_posts(const uint8_t *data, size_t size) {
    posts_state *posts = posting_view_bench_posts();
    uint32_t count = (uint32_t)(data[0] % 4u);
    for (uint32_t idx = 0; idx < count && 4u + idx * 4u < size; idx++) {
        size_t base = 4u + idx * 4u;
        posting_view_bench_post_spec spec = {.num = idx + 1u, .channel = data[base], .state = data[base + 1u],
                                             .text = "fuzz body",
                                             .stamp_us = (int64_t)(int8_t)data[base + 2u] * 1000000};
        posting_view_bench_seed_post(&spec);
        posts->entries[idx].image_count = data[base + 3u];
        posts->entries[idx].text_bytes = (uint16_t)data[base + 2u] * 64u;
        posts->entries[idx].lang[0] = (char)data[base];
        posts->entries[idx].lang[1] = (char)data[base + 1u];
        view_fuzz_seed_text(idx, data, size);
    }
}

static void view_fuzz_seed_pubs(const uint8_t *data, size_t size) {
    publications_book *pubs = posting_view_bench_pubs();
    uint32_t count = (uint32_t)(data[1] % 4u);
    for (uint32_t idx = 0; idx < count && 20u + idx * 4u < size; idx++) {
        size_t base = 20u + idx * 4u;
        posting_view_bench_pub_spec spec = {.num = idx + 1u, .channel = data[base], .state = data[base + 1u],
                                            .reason = data[base + 2u],
                                            .stamp_us = (int64_t)(int8_t)data[base + 3u] * 1000000,
                                            .url = "https://post.example/f"};
        posting_view_bench_seed_pub(&spec);
        pubs->records[idx].url_bytes = (uint16_t)data[base + 3u] * 4u;
    }
}

static const uint8_t VIEW_FUZZ_ACTIONS[12] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 19, 20, 21};

static void view_fuzz_build_answer(const uint8_t *data, uint32_t tail_len, editorial_posting_answered *ans) {
    memset(ans, 0, sizeof *ans);
    ans->call.ticket.conn = 1u + data[2];
    ans->call.ticket.caller = (data[35] & 7u) == 0 ? 0u : 1u;
    ans->call.address.system = 1u;
    ans->call.address.slot = 1u;
    ans->action = VIEW_FUZZ_ACTIONS[data[3] % 12u];
    ans->outcome = (uint8_t)(1u + (data[36] % 5u));
    ans->reason = data[37] % 64u;
    ans->revision = data[38];
    ans->count = data[39];
    ans->tail_bytes = (uint16_t)tail_len;
    if ((data[35] & 8u) != 0) posting_view_bench_id(ans->post_id, 0x10u, 1u);
}

static void view_fuzz_check_approval_show(const uint8_t *data, size_t size) {
    posting_content_state *content = posting_view_bench_content();
    approval_words_post post = {.content = content, .revision = 1u, .channel = 1u, .state = (uint8_t)(data[37] % 7u)};
    size_t cap = 16u + (size_t)(data[38] % (sizeof view_fuzz_with_room - 16u));
    posting_view_buf with_buf = {.data = view_fuzz_with_room, .cap = cap, .parts = &view_fuzz_parts};
    posting_view_buf plain_buf = {.data = view_fuzz_plain_room, .cap = cap};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    bool is_open;
    memset(&view_fuzz_parts, 0, sizeof view_fuzz_parts);
    posting_view_bench_id(post_id, 0x10u, 1u);
    posting_view_bench_id(event_id, 0x20u, 1u);
    post.post_id = post_id;
    post.event_id = event_id;
    is_open = approval_words_show_top(&with_buf, &post, (core_str_t){(const char *)data, size});
    view_fuzz_require(approval_words_show_top(&plain_buf, &post, (core_str_t){(const char *)data, size}) == is_open);
    approval_words_show_rest(&with_buf, &post, false);
    approval_words_show_rest(&plain_buf, &post, false);
    view_fuzz_require(with_buf.overflow == plain_buf.overflow && with_buf.used == plain_buf.used);
    view_fuzz_require(memcmp(view_fuzz_with_room, view_fuzz_plain_room, with_buf.used) == 0);
    view_fuzz_check_spans(&with_buf);
}

static void view_fuzz_check_waiting_page(void) {
    editorial_posting_answered ans;
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply reply;
    rows_data data;
    rows_place place = {0};
    memset(&ans, 0, sizeof ans);
    ans.call.ticket.conn = 13835058055282163719u;
    ans.call.ticket.caller = 1u;
    ans.call.address.system = 1u;
    ans.call.address.slot = 1u;
    ans.action = POSTING_TOOL_WAITING;
    ans.outcome = POSTING_OUTCOME_OK;
    if (posting_view_bench_render(&view_fuzz_bench, &ans, NULL, 0u) != EVTEST_OK) return;
    view_fuzz_require(posting_view_bench_count(&view_fuzz_bench, EDITORIAL_CALL_REPLY) == 1u);
    view_fuzz_require(posting_view_bench_count(&view_fuzz_bench, EDITORIAL_IO_BLOB_PART) == 0u);
    view_fuzz_require(posting_view_bench_count(&view_fuzz_bench, EDITORIAL_IO_BLOB_CLOSE) == 0u);
    if (!evtest_output(&view_fuzz_bench.kit.bench, 0u, &head, &payload) || head.len < CALL_REPLY_BYTES) abort();
    memcpy(&reply, payload, sizeof reply);
    view_fuzz_require(reply.is_error == 0u && reply.overflow == 0u);
    if (head.len == CALL_REPLY_BYTES) return;
    view_fuzz_require(rows_data_open(&data, payload + CALL_REPLY_BYTES, head.len - CALL_REPLY_BYTES,
                                     &posting_columns_waiting_table));
    while (rows_data_next(&data, &place)) {
    }
}

static char view_fuzz_json[65536];
static char view_fuzz_clean[16384];
static json_writer_t view_fuzz_writer;
static posting_page_show_work view_fuzz_work;
static posting_columns_show view_fuzz_show;
static char view_fuzz_sheet_copy[4096];

static void view_fuzz_check_said(const uint8_t *data, size_t size) {
    size_t use = size <= sizeof view_fuzz_sheet_copy ? size : sizeof view_fuzz_sheet_copy;
    posting_view_buf sheet = {.data = view_fuzz_sheet_copy, .cap = sizeof view_fuzz_sheet_copy, .used = use};
    posting_page_said_context ctx = {.show = &view_fuzz_show};
    posting_page_said_out out = {.notes = view_fuzz_work.notes, .note_ids = view_fuzz_work.note_ids[0],
                                 .note_id_cap = POSTING_PAGE_NOTE_ID_BYTES, .note_cap = POSTING_PAGE_NOTES_MAX};
    memcpy(view_fuzz_sheet_copy, data, use);
    posting_page_said_walk(&sheet, &ctx, &out);
    view_fuzz_require(out.note_count <= POSTING_PAGE_NOTES_MAX);
    for (uint32_t idx = 0u; idx < out.note_count; idx++) {
        core_str_t txt = out.notes[idx].text;
        bool in_sheet = txt.ptr >= view_fuzz_sheet_copy &&
                        (size_t)(txt.ptr - view_fuzz_sheet_copy) <= use &&
                        txt.len <= use - (size_t)(txt.ptr - view_fuzz_sheet_copy);
        view_fuzz_require(in_sheet);
        for (uint32_t other = idx + 1u; other < out.note_count; other++) {
            view_fuzz_require(!core_str_eq(out.notes[idx].note_id, out.notes[other].note_id));
        }
    }
}

static core_str_t view_fuzz_shown(void *ctx, uint8_t kind, core_str_t in_text) {
    (void)ctx;
    (void)kind;
    return in_text;
}

static void view_fuzz_walk_show_lists(const rows_data *data, rows_place place) {
    static const rows_words words = {.place = view_fuzz_clean, .capacity = sizeof view_fuzz_clean,
                                     .shown = view_fuzz_shown, .broken = {.ptr = "broken", .len = 6u}};
    core_buf_t out;
    (void)core_buf_init(&out, view_fuzz_json, sizeof view_fuzz_json);
    (void)json_w_init(&view_fuzz_writer, &out);
    view_fuzz_require(rows_data_write(data, place, &words, &view_fuzz_writer));
}

static void view_fuzz_check_show_page(void) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 13835058055282163719u, .caller = 1u},
                                               .address = {.system = 1u, .slot = 1u}},
                                      .action = POSTING_TOOL_SHOW, .outcome = POSTING_OUTCOME_OK};
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply reply;
    static rows_data data;
    rows_place place = {0};
    posting_view_bench_id(ans.post_id, 0x10u, 1u);
    if (posting_view_bench_render(&view_fuzz_bench, &ans, NULL, 0u) != EVTEST_OK) return;
    view_fuzz_require(posting_view_bench_count(&view_fuzz_bench, EDITORIAL_CALL_REPLY) == 1u);
    view_fuzz_require(posting_view_bench_count(&view_fuzz_bench, EDITORIAL_IO_BLOB_PART) == 0u);
    view_fuzz_require(posting_view_bench_count(&view_fuzz_bench, EDITORIAL_IO_BLOB_CLOSE) == 0u);
    if (!evtest_output(&view_fuzz_bench.kit.bench, 0u, &head, &payload) || head.len < CALL_REPLY_BYTES) abort();
    memcpy(&reply, payload, sizeof reply);
    view_fuzz_require(reply.overflow == 0u);
    if (reply.is_error != 0u || head.len == CALL_REPLY_BYTES) return;
    view_fuzz_require(rows_data_open(&data, payload + CALL_REPLY_BYTES, head.len - CALL_REPLY_BYTES,
                                     &posting_columns_show_table));
    while (rows_data_next(&data, &place)) view_fuzz_walk_show_lists(&data, place);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    editorial_posting_answered ans;
    uint32_t tail_len;
    evtest_rc status;
    if (!view_fuzz_ready) {
        view_fuzz_require(posting_view_bench_open(&view_fuzz_bench));
        view_fuzz_ready = true;
    }
    if (size < 40) return 0;
    posting_view_bench_reset_facts(&view_fuzz_bench);
    view_fuzz_seed_posts(data, size);
    view_fuzz_seed_pubs(data, size);
    tail_len = (uint32_t)(size - 40u <= EDITORIAL_POSTING_TAIL_MAX ? size - 40u : EDITORIAL_POSTING_TAIL_MAX);
    view_fuzz_build_answer(data, tail_len, &ans);
    status = posting_view_bench_render(&view_fuzz_bench, &ans, data + 40u, tail_len);
    view_fuzz_require(status != EVTEST_ARG);
    view_fuzz_require(posting_view_bench_records_valid(&view_fuzz_bench));
    view_fuzz_check_wait_row(data);
    view_fuzz_check_approval_show(data, size);
    if (status == EVTEST_OK) {
        view_fuzz_require(posting_view_bench_count(&view_fuzz_bench, EDITORIAL_CALL_REPLY) == 1u);
        view_fuzz_require(posting_view_bench_count(&view_fuzz_bench, EDITORIAL_IO_BLOB_PART) <= 1u);
    } else {
        view_fuzz_require(posting_view_bench_count(&view_fuzz_bench, EDITORIAL_CALL_REPLY) == 0u);
    }
    view_fuzz_check_waiting_page();
    view_fuzz_check_show_page();
    view_fuzz_check_said(data, size);
    return 0;
}
