#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_bench.h"
#include "lib/view/rows/rows.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { CALLS_MOST = 8, FRAGMENTS = 28, RAW_MOST = 512, ARGS_ROOM = 4096 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

static const char *const fragments[FRAGMENTS] = {
    "\"title\":\"Till\"",       "\"body\":\"Count the till.\\n\\tTwice\"", "\"steps\":[\"Open\",\"Close\"]", "\"tags\":[\"bar\",\"Cash\"]",
    "\"category\":255",         "\"access\":\"owners\"",                  "\"access\":\"staff\"",           "\"version\":1",
    "\"version\":2",            "\"offset\":3",                           "\"text\":\"till\"",              "\"tag\":\"cash\"",
    "\"title\":\"\\u0000\"",    "\"steps\":[\"\"]",                       "\"category\":256",               "\"body\":\"\\u0416\"",
    "\"linked\":false",         "\"archived\":false",                    "\"archived\":true",              "\"stale\":true",
    "\"roles\":[\"bar\",\"door\"]", "\"roles\":[\"cook\"]",                   "\"positions\":[1,32]",           "\"positions\":[]",
    "\"everyone\":true",          "\"people\":[2,1]",                      "\"people\":[3,9]",             "\"everyone\":false"};

static const uint32_t people[] = {BENCH_OWNER, BENCH_STAFF, BENCH_GONE, BENCH_STRANGER};
static char arguments[ARGS_ROOM];
static uint32_t articles[CALLS_MOST];
static uint32_t article_count;

static uint8_t next_byte(fuzz_reader *reader) {
    if (reader->place >= reader->size) return 0;
    return reader->data[reader->place++];
}

static void require(bool holds) {
    if (!holds) abort();
}

static void put_article(fuzz_reader *reader, size_t *used) {
    uint8_t pick = next_byte(reader);
    uint32_t article = article_count == 0u || pick == 0xFFu ? pick : articles[pick % article_count];
    *used += (size_t)snprintf(arguments + *used, sizeof arguments - *used, "\"article\":%u", article);
}

static void put_target(fuzz_reader *reader, size_t *used) {
    uint8_t pick = next_byte(reader);
    uint32_t target = article_count == 0u || pick == 0xFFu ? pick : articles[pick % article_count];
    if ((pick & 0x40u) != 0u) return;
    *used += (size_t)snprintf(arguments + *used, sizeof arguments - *used, ",\"target\":%u", target);
}

static void build_arguments(fuzz_reader *reader) {
    uint8_t count = next_byte(reader) % 6u;
    size_t used = 1;
    arguments[0] = '{';
    put_article(reader, &used);
    put_target(reader, &used);
    for (uint8_t index = 0; index < count; index++) {
        const char *fragment = fragments[next_byte(reader) % FRAGMENTS];
        used += (size_t)snprintf(arguments + used, sizeof arguments - used, ",%s", fragment);
    }
    (void)snprintf(arguments + used, sizeof arguments - used, "}");
}

static void raw_arguments(fuzz_reader *reader) {
    size_t length = next_byte(reader) % RAW_MOST;
    if (length > reader->size - reader->place) length = reader->size - reader->place;
    memcpy(arguments, reader->data + reader->place, length);
    arguments[length] = 0;
    reader->place += length;
}

static void remember_article(void) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    knowhow_article_set event;
    if (knowhow_ask_bench_output_kind(0) != KNOWHOW_ARTICLE_SET || !knowhow_ask_bench_output_payload(0, &payload, &bytes)) return;
    memcpy(&event, payload, sizeof event);
    if (article_count < CALLS_MOST) articles[article_count++] = event.article;
}

static void follow_up(fuzz_reader *reader) {
    uint8_t choice = next_byte(reader) % 4u;
    if (knowhow_ask_bench_outputs() == 1u && knowhow_ask_bench_output_kind(0) == KNOWHOW_VERSION_WANTED) {
        require(bench_wanted() == EVTEST_OK);
    }
    remember_article();
    require(knowhow_ask_bench_fold_outputs() == EVTEST_OK);
    if (choice == 0u && bench_store(IO_STORED_OK) == EVTEST_OK) require(knowhow_ask_bench_fold_outputs() == EVTEST_OK);
    if (choice == 1u) bench_at(bench_time_us + KNOWHOW_ASK_WAIT_US + 1);
    if (choice == 2u) bench_at(bench_time_us + (int64_t)KNOWHOW_ASK_STALE_DAYS * 86400000000);
}

static void knowhow_ask_fuzz_check_page(uint16_t tool, uint32_t person) {
    const rows_table *table = &knowhow_columns_found_table;
    call_request call = {.ticket = {.conn = 13835058055282163719u, .person = person, .tool = tool, .caller = CALL_CALLER_PERSON},
                         .starts = BENCH_STARTS, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT},
                         .args_bytes = knowhow_ask_bench_length(arguments)};
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    call_reply fixed;
    rows_data data;
    rows_place found = {0};
    if (tool == KNOWHOW_TOOL_LIST) table = &knowhow_columns_list_table;
    if (tool == KNOWHOW_TOOL_GET) table = &knowhow_columns_get_table;
    require(knowhow_ask_bench_send(&call, arguments, call.args_bytes) == EVTEST_OK);
    require(knowhow_ask_bench_outputs() == 1u && knowhow_ask_bench_output_kind(0) == KNOWHOW_CALL_REPLY);
    require(knowhow_ask_bench_output_payload(0, &payload, &bytes) && bytes >= CALL_REPLY_BYTES);
    memcpy(&fixed, payload, sizeof fixed);
    require(fixed.overflow == 0u && fixed.bytes <= bytes - CALL_REPLY_BYTES);
    if (fixed.is_error != 0u) {
        require(fixed.bytes == 0u);
        return;
    }
    require(rows_data_open(&data, payload + CALL_REPLY_BYTES, fixed.bytes, table));
    require(!rows_data_unnamed(&data, &found) && !rows_data_idless(&data, &found));
}

static void knowhow_ask_fuzz_check_get_piece(fuzz_reader *reader, uint32_t person) {
    uint32_t article = article_count == 0u ? 1u : articles[next_byte(reader) % article_count];
    uint32_t piece = (uint32_t)next_byte(reader) * 17u;
    (void)snprintf(arguments, sizeof arguments, "{\"article\":%u,\"piece\":%u}", article, piece);
    require(knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, person, arguments) == EVTEST_OK);
    require(knowhow_ask_bench_outputs() >= 1u);
    if (knowhow_ask_bench_outputs() == 1u && knowhow_ask_bench_output_kind(0) == KNOWHOW_VERSION_WANTED) require(bench_wanted() == EVTEST_OK);
    knowhow_ask_fuzz_check_page(KNOWHOW_TOOL_GET, person);
}

static void one_call(fuzz_reader *reader) {
    uint16_t tool = (uint16_t)(1u + next_byte(reader) % (KNOWHOW_TOOLS - 1u));
    uint32_t person = people[next_byte(reader) % 4u];
    if (next_byte(reader) < 0x20u) {
        raw_arguments(reader);
    } else {
        build_arguments(reader);
    }
    require(knowhow_ask_bench_ask_as(tool, person, arguments) == EVTEST_OK);
    require(knowhow_ask_bench_outputs() >= 1u);
    if (tool == KNOWHOW_TOOL_LIST || tool == KNOWHOW_TOOL_SEARCH || tool == KNOWHOW_TOOL_GET) {
        knowhow_ask_fuzz_check_page(tool, person);
    }
    follow_up(reader);
    if (tool == KNOWHOW_TOOL_GET) knowhow_ask_fuzz_check_get_piece(reader, person);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size};
    article_count = 0;
    require(knowhow_ask_bench_reset());
    for (uint32_t call = 0; call < CALLS_MOST && reader.place < reader.size; call++) one_call(&reader);
    return 0;
}
