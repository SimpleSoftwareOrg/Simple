#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_data_kit.h"
#include "systems/house/knowhow/knowhow_pieces/knowhow_pieces.h"

enum { GPIECE_BUF = 62000, GPIECE_JSON = 65488, GPIECE_WORDS = 2048, GPIECE_ARENA = 131072 };

static char gpiece_args[1024];
static char gpiece_steps[17000];
static char gpiece_body[GPIECE_BUF];
static char gpiece_json[GPIECE_JSON];
static char gpiece_words[GPIECE_WORDS];
static unsigned char gpiece_arena[GPIECE_ARENA];
static knowhow_keep_state gpiece_state;
static call_reply gpiece_fixed;
static const unsigned char *gpiece_tail;

static bool knowhow_ask_gpiece_open(uint32_t person, const char *args, rows_data *data) {
    gpiece_fixed = (call_reply){0};
    gpiece_tail = NULL;
    if (knowhow_ask_dkit_ask(KNOWHOW_TOOL_GET, person, knowhow_ask_dkit_page_conn, args) != EVTEST_OK) return false;
    return knowhow_ask_dkit_check_page(&knowhow_columns_get_table, &gpiece_fixed, data, &gpiece_tail);
}

static bool knowhow_ask_gpiece_json(const rows_data *data) {
    rows_words words = {.place = gpiece_words, .capacity = sizeof gpiece_words,
                        .shown = knowhow_ask_dkit_clean_keep, .broken = core_str_from_cstr("(broken)")};
    core_buf_t buffer;
    json_writer_t writer;
    core_arena_t arena;
    const json_value_t *root = NULL;
    rows_place place = {0};
    if (!core_buf_init(&buffer, gpiece_json, sizeof gpiece_json) || !json_w_init(&writer, &buffer)) return false;
    json_w_begin_array(&writer);
    while (rows_data_next(data, &place)) {
        if (!rows_data_write(data, place, &words, &writer)) return false;
    }
    json_w_end_array(&writer);
    if (!json_w_done(&writer) || !core_arena_init(&arena, gpiece_arena, sizeof gpiece_arena)) return false;
    return json_parse(&arena, core_buf_str(&buffer), NULL, (json_output_t){&root, NULL}) == JSON_OK;
}

static uint32_t knowhow_ask_gpiece_put_part(uint32_t place, const char *part, size_t len) {
    if (len > 0u) memcpy(gpiece_state.text.pool + place, part, len);
    place += len & UINT32_MAX;
    gpiece_state.text.pool[place] = 0;
    return place + 1u;
}

static void knowhow_ask_gpiece_preset(const char *steps, const char *body) {
    size_t steps_len = strlen(steps);
    size_t body_len = strlen(body);
    uint32_t place = 0;
    knowhow_keep_version *ver = NULL;
    knowhow_text_entry *entry = NULL;
    memset(&gpiece_state, 0, sizeof gpiece_state);
    gpiece_state.book = *knowhow_ask_bench_book();
    gpiece_state.text = *bench_text();
    ver = &gpiece_state.book.articles[0].versions[0];
    entry = &gpiece_state.text.entries[0];
    ver->sizes[KNOWHOW_PART_STEPS] = steps_len & UINT16_MAX;
    ver->sizes[KNOWHOW_PART_BODY] = body_len & UINT16_MAX;
    ver->sizes[KNOWHOW_PART_TAGS] = 0;
    entry->sizes[KNOWHOW_PART_STEPS] = steps_len & UINT16_MAX;
    entry->sizes[KNOWHOW_PART_BODY] = body_len & UINT16_MAX;
    entry->sizes[KNOWHOW_PART_TAGS] = 0;
    entry->start = 0;
    place = knowhow_ask_gpiece_put_part(entry->sizes[KNOWHOW_PART_TITLE] + 1u, body, body_len);
    place = knowhow_ask_gpiece_put_part(place, steps, steps_len);
    entry->bytes = place;
    gpiece_state.text.used = place;
    (void)knowhow_ask_bench_preset(&gpiece_state);
}

static void knowhow_ask_gpiece_check_bad(ctest_t *test, uint32_t article) {
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"piece\":4096}", article);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_GET, BENCH_STAFF, gpiece_args, "piece must be a number from 0 to 4095\n"));
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"piece\":\"abc\"}", article);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_GET, BENCH_STAFF, gpiece_args, "piece must be a number from 0 to 4095\n"));
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"offset\":0,\"piece\":0}", article);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_GET, BENCH_STAFF, gpiece_args, "give offset or piece, not both\n"));
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"piece\":0,\"offset\":0}", article);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_GET, BENCH_STAFF, gpiece_args, "give offset or piece, not both\n"));
}

static void knowhow_ask_gpiece_args_and_bounds(ctest_t *test) {
    bool is_error = false;
    uint32_t article = 0;
    CHECK(test, knowhow_ask_bench_reset());
    article = bench_create("{\"title\":\"T\",\"body\":\"One.\\n\\nTwo.\",\"steps\":[\"Alpha\",\"Beta\"]}");
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u}", article);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, gpiece_args), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "1. Alpha\n2. Beta\n") != NULL && !is_error);
    knowhow_ask_gpiece_check_bad(test, article);
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"piece\":4}", article);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_GET, BENCH_STAFF, gpiece_args,
                                 "piece is past the end of the article, which has 4 pieces\n"));
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"offset\":1}", article);
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_GET, BENCH_STAFF, gpiece_args));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_GET, BENCH_STAFF, "{\"article\":999999,\"piece\":4096}",
                                 "Not found: there is no know-how article 999999.\n"));
}

static void knowhow_ask_gpiece_text_step_long_and_body(ctest_t *test) {
    static char no_piece[4096];
    static char piece_zero[4096];
    bool is_error = false;
    uint32_t article = 0;
    const char *reply = NULL;
    CHECK(test, knowhow_ask_bench_reset());
    memset(gpiece_steps, 'S', 900);
    gpiece_steps[900] = 0;
    article = bench_create("{\"title\":\"T\",\"body\":\"Head\\n\\nTail.\",\"steps\":[\"First\",\"Second\"]}");
    knowhow_ask_gpiece_preset(gpiece_steps, "Head\n\nTail.");
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u}", article);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, gpiece_args), EVTEST_OK);
    (void)snprintf(no_piece, sizeof no_piece, "%s", knowhow_ask_bench_reply(&is_error));
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"piece\":0}", article);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, gpiece_args), EVTEST_OK);
    (void)snprintf(piece_zero, sizeof piece_zero, "%s", knowhow_ask_bench_reply(&is_error));
    CHECK_EQ_STR(test, piece_zero, no_piece);
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"piece\":1}", article);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, gpiece_args), EVTEST_OK);
    reply = knowhow_ask_bench_reply(&is_error);
    CHECK(test, !is_error && strstr(reply, "Steps:\nS") != NULL && strstr(reply, "1. ") == NULL);
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"piece\":3}", article);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, gpiece_args), EVTEST_OK);
    reply = knowhow_ask_bench_reply(&is_error);
    CHECK(test, !is_error && strstr(reply, "\n\nTail.\n") != NULL && strstr(reply, "Steps:") == NULL);
}

static void knowhow_ask_gpiece_check_case(ctest_t *test, const char *body, const char *want_pieces) {
    rows_data data;
    rows_place place = {0};
    uint32_t article = 0;
    CHECK(test, knowhow_ask_bench_reset());
    article = bench_create("{\"title\":\"Shape\"}");
    if (body != NULL) knowhow_ask_gpiece_preset("", body);
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"piece\":0}", article);
    CHECK(test, knowhow_ask_gpiece_open(BENCH_STAFF, gpiece_args, &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "pieces", want_pieces));
    CHECK(test, knowhow_ask_dkit_absent(&data, place, "next"));
}

static void knowhow_ask_gpiece_empty_shapes(ctest_t *test) {
    knowhow_ask_gpiece_check_case(test, NULL, "0");
    knowhow_ask_gpiece_check_case(test, "# One\n\n# Two", "2");
    knowhow_ask_gpiece_check_case(test, "A\n\n****\n\nB\n\n****", "4");
}

static void knowhow_ask_gpiece_fill_repeated(uint32_t count) {
    size_t used = 0;
    for (uint32_t item = 0; item < count; item++) {
        memcpy(gpiece_body + used, "a\n\n", 3);
        used += 3;
    }
    gpiece_body[used - 2u] = 0;
}

static void knowhow_ask_gpiece_check_cost_at(ctest_t *test, uint32_t article, uint32_t piece) {
    uint32_t max_walk = piece == 0u ? 17000u : 33000u;
    uint32_t max_plain = piece == 0u ? 200u : 10u;
    rows_data data;
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"piece\":%u}", article, piece);
    CHECK(test, knowhow_ask_gpiece_open(BENCH_STAFF, gpiece_args, &data));
    CHECK(test, bench_text_reads() > 0u && bench_text_reads() <= max_walk);
    CHECK(test, bench_comparisons() > 0u && bench_comparisons() <= max_plain);
}

static void knowhow_ask_gpiece_cost_4096(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    uint32_t article = 0;
    CHECK(test, knowhow_ask_bench_reset());
    article = bench_create("{\"title\":\"Huge\"}");
    knowhow_ask_gpiece_fill_repeated(4096u);
    knowhow_ask_gpiece_preset("", gpiece_body);
    knowhow_ask_gpiece_check_cost_at(test, article, 0);
    CHECK(test, knowhow_ask_gpiece_open(BENCH_STAFF, gpiece_args, &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "pieces", "4096"));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "next", "40"));
    knowhow_ask_gpiece_check_cost_at(test, article, 4095);
}

static void knowhow_ask_gpiece_build_60k(void) {
    size_t steps_used = 0;
    size_t body_used = 0;
    for (uint32_t step = 0; step < 64u; step++) {
        steps_used += (size_t)snprintf(gpiece_steps + steps_used, sizeof gpiece_steps - steps_used, "Step %u\n", step + 1u);
    }
    gpiece_steps[steps_used - 1u] = 0;
    body_used += (size_t)snprintf(gpiece_body + body_used, sizeof gpiece_body - body_used, "# Start\n\n- Bullet\n\n2. Two\n\n");
    while (body_used + 420u < 58000u) {
        for (uint32_t rep = 0; rep < 200u; rep++) {
            memcpy(gpiece_body + body_used, "\xd0\x96", 2);
            body_used += 2;
        }
        memcpy(gpiece_body + body_used, "\n\n", 2);
        body_used += 2;
    }
    gpiece_body[body_used] = 0;
}

static bool knowhow_ask_gpiece_step_page(ctest_t *test, uint32_t article, uint32_t *cursor) {
    rows_data data;
    rows_place place = {0};
    char copy[16] = {0};
    core_str_t next_cell;
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"piece\":%u}", article, *cursor);
    CHECK(test, knowhow_ask_gpiece_open(BENCH_STAFF, gpiece_args, &data));
    CHECK(test, knowhow_ask_gpiece_json(&data));
    CHECK(test, rows_data_next(&data, &place));
    next_cell = knowhow_ask_dkit_cell(&data, place, "next");
    if (next_cell.ptr == NULL) return false;
    CHECK(test, next_cell.len < sizeof copy);
    memcpy(copy, next_cell.ptr, next_cell.len < sizeof copy ? next_cell.len : sizeof copy - 1u);
    *cursor = strtoul(copy, NULL, 10) & UINT32_MAX;
    return true;
}

static void knowhow_ask_gpiece_walk_60k(ctest_t *test) {
    uint32_t article = 0;
    uint32_t cursor = 0;
    uint32_t pages = 0;
    uint32_t expected_total = 0;
    static knowhow_pieces walk;
    knowhow_piece item;
    CHECK(test, knowhow_ask_bench_reset());
    article = bench_create("{\"title\":\"SixtyK\"}");
    knowhow_ask_gpiece_build_60k();
    knowhow_ask_gpiece_preset(gpiece_steps, gpiece_body);
    knowhow_pieces_open(&walk, core_str_from_cstr(gpiece_steps), core_str_from_cstr(gpiece_body));
    while (knowhow_pieces_next(&walk, &item)) expected_total++;
    do {
        pages++;
        CHECK(test, pages < 60u);
    } while (knowhow_ask_gpiece_step_page(test, article, &cursor));
    CHECK(test, expected_total > 100u && pages <= 50u);
}

static void knowhow_ask_gpiece_more_than_4096(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    uint32_t article = 0;
    CHECK(test, knowhow_ask_bench_reset());
    article = bench_create("{\"title\":\"Over4096\"}");
    knowhow_ask_gpiece_fill_repeated(4100u);
    knowhow_ask_gpiece_preset("", gpiece_body);
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"piece\":4095}", article);
    CHECK(test, knowhow_ask_gpiece_open(BENCH_STAFF, gpiece_args, &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "pieces", "4096"));
    CHECK(test, knowhow_ask_dkit_absent(&data, place, "next"));
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"piece\":4096}", article);
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_GET, BENCH_STAFF, gpiece_args));
}

static void knowhow_ask_gpiece_same_steps_and_800(ctest_t *test) {
    static const char *const marks[3] = {"1. One", "2. Two", "3. Three"};
    bool is_error = false;
    const char *text = NULL;
    rows_data data;
    rows_place place = {0};
    uint32_t article = 0;
    CHECK(test, knowhow_ask_bench_reset());
    memset(gpiece_body, 'B', 800);
    gpiece_body[800] = 0;
    article = bench_create("{\"title\":\"Steps\",\"steps\":[\"One\",\"Two\",\"Three\"]}");
    knowhow_ask_gpiece_preset("One\nTwo\nThree", gpiece_body);
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u}", article);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, gpiece_args), EVTEST_OK);
    text = knowhow_ask_bench_reply(&is_error);
    CHECK(test, !is_error && strstr(text, "1. One\n2. Two\n3. Three\n") != NULL);
    CHECK(test, knowhow_ask_gpiece_open(BENCH_STAFF, gpiece_args, &data));
    CHECK(test, rows_data_next(&data, &place));
    for (uint32_t index = 0; index < 3u; index++) {
        CHECK(test, knowhow_ask_dkit_contains(gpiece_tail, gpiece_fixed.bytes, marks[index]));
    }
    CHECK(test, knowhow_ask_dkit_cell_eq(&data, place, "pieces", "4"));
    CHECK(test, knowhow_ask_dkit_absent(&data, place, "next"));
}

static uint32_t knowhow_ask_gpiece_put_tokens(char *dest, size_t room, uint32_t first, uint32_t count) {
    size_t used = 0;
    for (uint32_t offset = 0; offset < count; offset++) {
        if (offset > 0u) dest[used++] = ' ';
        used += (size_t)snprintf(dest + used, room - used, "w%05u", first + offset);
    }
    return used & UINT32_MAX;
}

static uint32_t knowhow_ask_gpiece_build_words(void) {
    uint32_t token = 1;
    size_t steps_used = 0;
    size_t body_used = 0;
    steps_used += knowhow_ask_gpiece_put_tokens(gpiece_steps + steps_used, sizeof gpiece_steps - steps_used, token, 140u);
    token += 140u;
    gpiece_steps[steps_used++] = '\n';
    steps_used += knowhow_ask_gpiece_put_tokens(gpiece_steps + steps_used, sizeof gpiece_steps - steps_used, token, 5u);
    token += 5u;
    gpiece_steps[steps_used] = 0;
    for (uint32_t block = 0; block < 4u; block++) {
        if (block > 0u) {
            memcpy(gpiece_body + body_used, "\n\n", 2);
            body_used += 2;
        }
        body_used += knowhow_ask_gpiece_put_tokens(gpiece_body + body_used, sizeof gpiece_body - body_used, token, 280u);
        token += 280u;
    }
    gpiece_body[body_used] = 0;
    return token - 1u;
}

static bool knowhow_ask_gpiece_parse_page(const rows_data *data, core_arena_t *arena, const json_value_t **root) {
    rows_words words = {.place = gpiece_words, .capacity = sizeof gpiece_words,
                        .shown = knowhow_ask_dkit_clean_keep, .broken = core_str_from_cstr("(broken)")};
    core_buf_t buffer;
    json_writer_t writer;
    rows_place place = {0};
    if (!core_buf_init(&buffer, gpiece_json, sizeof gpiece_json) || !json_w_init(&writer, &buffer)) return false;
    if (!rows_data_next(data, &place) || !rows_data_write(data, place, &words, &writer) || !json_w_done(&writer)) return false;
    if (!core_arena_init(arena, gpiece_arena, sizeof gpiece_arena)) return false;
    return json_parse(arena, core_buf_str(&buffer), NULL, (json_output_t){root, NULL}) == JSON_OK;
}

static core_str_t knowhow_ask_gpiece_skip_prefix(ctest_t *test, core_str_t words, uint32_t expected_token) {
    if (expected_token == 1u) {
        CHECK(test, words.len >= 3u && memcmp(words.ptr, "1. ", 3) == 0);
        if (words.len >= 3u) return (core_str_t){words.ptr + 3u, words.len - 3u};
    }
    if (expected_token == 141u) {
        CHECK(test, words.len >= 3u && memcmp(words.ptr, "2. ", 3) == 0);
        if (words.len >= 3u) return (core_str_t){words.ptr + 3u, words.len - 3u};
    }
    return words;
}

static void knowhow_ask_gpiece_check_tokens(ctest_t *test, core_str_t words, uint32_t *token) {
    core_str_t rest = knowhow_ask_gpiece_skip_prefix(test, words, *token);
    size_t pos = 0;
    CHECK(test, rest.len > 0u);
    while (pos < rest.len) {
        size_t start = pos;
        char want[16];
        while (pos < rest.len && rest.ptr[pos] != ' ') pos++;
        (void)snprintf(want, sizeof want, "w%05u", *token);
        CHECK_EQ_U64(test, pos - start, 6);
        if (pos - start == 6u) CHECK(test, memcmp(rest.ptr + start, want, 6) == 0);
        (*token)++;
        if (pos < rest.len) pos++;
    }
}

static void knowhow_ask_gpiece_check_piece_node(ctest_t *test, const json_value_t *piece_obj,
                                                uint32_t *piece_index, uint32_t *token) {
    char want_id[16];
    core_str_t got_id = {0};
    core_str_t words = {0};
    const json_value_t *body = json_obj_get(piece_obj, core_str_from_cstr("body"));
    const json_value_t *body_item = json_at(body, 0);
    (void)snprintf(want_id, sizeof want_id, "%u", *piece_index);
    CHECK(test, json_get_str(json_obj_get(piece_obj, core_str_from_cstr("id")), &got_id));
    CHECK(test, got_id.ptr != NULL && core_str_eq(got_id, core_str_from_cstr(want_id)));
    CHECK(test, json_len(body) == 1u && json_get_str(json_obj_get(body_item, core_str_from_cstr("words")), &words));
    knowhow_ask_gpiece_check_tokens(test, words, token);
    (*piece_index)++;
}

static bool knowhow_ask_gpiece_read_next(ctest_t *test, const rows_data *data, uint32_t piece_index, uint32_t *cursor) {
    rows_place place = {0};
    core_str_t next_cell;
    char copy[16] = {0};
    CHECK(test, rows_data_next(data, &place));
    next_cell = knowhow_ask_dkit_cell(data, place, "next");
    if (next_cell.ptr == NULL) {
        *cursor = piece_index;
        return false;
    }
    CHECK(test, next_cell.len < sizeof copy);
    memcpy(copy, next_cell.ptr, next_cell.len < sizeof copy ? next_cell.len : sizeof copy - 1u);
    *cursor = strtoul(copy, NULL, 10) & UINT32_MAX;
    CHECK_EQ_U64(test, *cursor, piece_index);
    return true;
}

__attribute__((noinline)) static bool knowhow_ask_gpiece_walk_one_page(ctest_t *test, uint32_t article, uint32_t *cursor, uint32_t *token) {
    rows_data data;
    core_arena_t arena;
    const json_value_t *root = NULL;
    const json_value_t *list = NULL;
    uint32_t piece_index = *cursor;
    (void)snprintf(gpiece_args, sizeof gpiece_args, "{\"article\":%u,\"piece\":%u}", article, *cursor);
    CHECK(test, knowhow_ask_gpiece_open(BENCH_STAFF, gpiece_args, &data));
    CHECK(test, knowhow_ask_gpiece_parse_page(&data, &arena, &root));
    list = json_obj_get(root, core_str_from_cstr("text"));
    CHECK(test, json_len(list) > 0u);
    for (size_t item = 0; item < json_len(list); item++) {
        knowhow_ask_gpiece_check_piece_node(test, json_at(list, item), &piece_index, token);
    }
    return knowhow_ask_gpiece_read_next(test, &data, piece_index, cursor);
}

static void knowhow_ask_gpiece_walk_words(ctest_t *test) {
    uint32_t total_tokens = 0;
    uint32_t article = 0;
    uint32_t cursor = 0;
    uint32_t token = 1;
    uint32_t pages = 0;
    static rows_data data;
    rows_place place = {0};
    char total_text[16];
    CHECK(test, knowhow_ask_bench_reset());
    article = bench_create("{\"title\":\"WordsWalk\"}");
    total_tokens = knowhow_ask_gpiece_build_words();
    knowhow_ask_gpiece_preset(gpiece_steps, gpiece_body);
    do {
        pages++;
        CHECK(test, pages < 20u);
    } while (knowhow_ask_gpiece_walk_one_page(test, article, &cursor, &token));
    CHECK(test, pages >= 3u);
    CHECK_EQ_U64(test, token, total_tokens + 1u);
    (void)snprintf(total_text, sizeof total_text, "%u", cursor);
    CHECK(test, knowhow_ask_gpiece_open(BENCH_STAFF, gpiece_args, &data));
    CHECK(test, rows_data_next(&data, &place) && knowhow_ask_dkit_cell_eq(&data, place, "pieces", total_text));
}

CTEST_SUITE("knowhow_ask_get_piece",
            {"args_and_bounds", knowhow_ask_gpiece_args_and_bounds},
            {"text_step_long_and_body", knowhow_ask_gpiece_text_step_long_and_body},
            {"empty_shapes", knowhow_ask_gpiece_empty_shapes},
            {"cost_4096", knowhow_ask_gpiece_cost_4096},
            {"walk_60k", knowhow_ask_gpiece_walk_60k},
            {"walk_words", knowhow_ask_gpiece_walk_words},
            {"more_than_4096", knowhow_ask_gpiece_more_than_4096},
            {"same_steps_and_800", knowhow_ask_gpiece_same_steps_and_800})
