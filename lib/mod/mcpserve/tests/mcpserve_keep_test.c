#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

enum { BIG_SUMMARY = 20000, OTHER_BYTE = 1, KEPT_ONE_MORE = MCPSERVE_KEPT_ROWS + 1, ONE_OFFS = 3 };

static const char list_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/list\"}";
static const char *const one_off_bodies[ONE_OFFS] = {"{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}",
                                                     "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}",
                                                     "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/list\"}"};
static const char initialize_body[] =
    "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-06-18\"}}";
static char summary[BIG_SUMMARY];
static char answer[BENCH_ANSWER_ROOM];

static bool open_big_as(bool keeping, char fill) {
    endpoints_state *table = mcpserve_bench_table();
    menu_default(table);
    memset(summary, fill, sizeof summary);
    table->menu.families[1].summary = menu_put(table, summary, sizeof summary);
    return keeping ? bench_open_keeping(table) : bench_open_with(table);
}

static bool open_big(bool keeping) {
    return open_big_as(keeping, 's');
}

static uint32_t ask(uint64_t conn, const char *body) {
    bench_http http = mcpserve_bench_call(conn, "member@example.test", body);
    if (bench_step_http(&http) != EVTEST_OK) return 0;
    return mcpserve_bench_answer(conn, answer, sizeof answer);
}

static uint64_t stream_of(const uint8_t *hash) {
    uint64_t stream = 0;
    memcpy(&stream, hash, sizeof stream);
    return stream;
}

static bool stored_as(const uint8_t *hash, uint32_t bytes, uint8_t outcome, uint8_t source) {
    io_blob_stored stored;
    memset(&stored, 0, sizeof stored);
    stored.stream = stream_of(hash);
    stored.bytes = bytes;
    stored.system = BENCH_FRONT + 1u;
    stored.source = source;
    stored.outcome = outcome;
    memcpy(stored.hash, hash, sizeof stored.hash);
    return mcpserve_bench_fold(BENCH_BLOB_STORED, &stored, sizeof stored) == EVTEST_OK;
}

static mcpserve_answer_kept nth_note(uint32_t nth) {
    bench_record record;
    mcpserve_answer_kept note;
    memset(&note, 0, sizeof note);
    if (bench_nth(BENCH_ANSWER_KEPT, nth, &record)) memcpy(&note, record.payload, sizeof note);
    return note;
}

static uint32_t list_twice(ctest_t *test, uint8_t *hash) {
    uint32_t bytes = ask(111, list_body);
    CHECK(test, bytes >= MCPSERVE_KEPT_LEAST);
    CHECK(test, sha256_of(answer, bytes, hash));
    CHECK_EQ_U64(test, ask(112, list_body), bytes);
    return bytes;
}

static uint32_t list_and_store(ctest_t *test, uint8_t *hash) {
    uint32_t bytes = list_twice(test, hash);
    CHECK(test, stored_as(hash, bytes, IO_STORED_OK, IO_SOURCE_PARTS));
    return bytes;
}

static bool closed_as(uint64_t conn, uint8_t reason) {
    http_closed closed;
    memset(&closed, 0, sizeof closed);
    closed.conn = conn;
    closed.reason = reason;
    return mcpserve_bench_fold(BENCH_CLOSED, &closed, sizeof closed) == EVTEST_OK;
}

static const mcpserve_kept *kept(void) {
    return evtest_state(&mcpserve_bench_kit()->bench, "mcpserve.kept", NULL);
}

static void t_the_first_sighting_is_only_noted(ctest_t *test) {
    mcpserve_answer_kept note;
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = 0;
    CHECK(test, open_big(true));
    bytes = ask(111, list_body);
    CHECK(test, bytes >= MCPSERVE_KEPT_LEAST && sha256_of(answer, bytes, hash));
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_PART), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_CLOSE), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_ANSWER_KEPT), 1);
    note = nth_note(0);
    CHECK_EQ_U64(test, note.how, MCPSERVE_KEPT_SEEN);
    CHECK_EQ_U64(test, note.conn, 111);
    CHECK_EQ_U64(test, note.bytes, bytes);
    CHECK(test, memcmp(note.hash, hash, sizeof hash) == 0);
    CHECK_EQ_U64(test, kept()->rows[0].phase, MCPSERVE_KEPT_ONCE);
}

static void t_the_second_sighting_is_sent_inline_and_streamed(ctest_t *test) {
    bench_record record;
    io_blob_part part;
    io_blob_close close;
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = 0;
    CHECK(test, open_big(true));
    bytes = list_twice(test, hash);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_PART), 1);
    CHECK(test, bench_nth(BENCH_BLOB_PART, 0, &record));
    memcpy(&part, record.payload, sizeof part);
    CHECK_EQ_U64(test, part.bytes, bytes);
    CHECK_EQ_U64(test, part.stream, stream_of(hash));
    CHECK(test, memcmp(record.payload + sizeof part, answer, bytes) == 0);
    CHECK(test, bench_nth(BENCH_BLOB_CLOSE, 0, &record));
    memcpy(&close, record.payload, sizeof close);
    CHECK_EQ_U64(test, close.parts, 1);
    CHECK_EQ_U64(test, close.bytes, bytes);
    CHECK_EQ_U64(test, close.stream, part.stream);
    CHECK_EQ_U64(test, nth_note(0).how, MCPSERVE_KEPT_STREAMED);
    CHECK_EQ_U64(test, kept()->rows[0].phase, MCPSERVE_KEPT_STREAMING);
}

static void t_one_off_answers_never_reach_the_store(ctest_t *test) {
    CHECK(test, open_big(true));
    for (uint32_t nth = 0; nth < ONE_OFFS; nth++) {
        CHECK(test, ask(111 + nth, one_off_bodies[nth]) >= MCPSERVE_KEPT_LEAST);
        CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_PART), 0);
        CHECK_EQ_U64(test, nth_note(0).how, MCPSERVE_KEPT_SEEN);
    }
    CHECK_EQ_U64(test, kept()->next, ONE_OFFS);
}

static void t_a_stored_answer_is_sent_as_its_blob(ctest_t *test) {
    bench_record record;
    http_send_blob sent;
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = 0;
    CHECK(test, open_big(true));
    bytes = list_and_store(test, hash);
    CHECK_EQ_U64(test, ask(113, list_body), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_PART), 0);
    CHECK(test, bench_nth(BENCH_SEND_BLOB, 0, &record));
    memcpy(&sent, record.payload, sizeof sent);
    CHECK_EQ_U64(test, record.head.len, HTTP_SEND_BLOB_BYTES);
    CHECK_EQ_U64(test, sent.conn, 113);
    CHECK_EQ_U64(test, sent.bytes, bytes);
    CHECK(test, memcmp(sent.hash, hash, sizeof hash) == 0);
    CHECK_EQ_U64(test, nth_note(0).how, MCPSERVE_KEPT_BY_BLOB);
    CHECK_EQ_U64(test, kept()->rows[0].conn, 113);
    CHECK(test, bench_call_of(113) == NULL);
}

static void t_a_refused_blob_is_answered_inline_and_stored_again(ctest_t *test) {
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = 0;
    CHECK(test, open_big(true));
    bytes = list_and_store(test, hash);
    CHECK_EQ_U64(test, ask(113, list_body), 0);
    CHECK(test, closed_as(113, HTTP_CLOSED_SEND_FAILED));
    CHECK_EQ_U64(test, kept()->rows[0].phase, MCPSERVE_KEPT_ONCE);
    CHECK_EQ_U64(test, kept()->failed, 1);
    CHECK_EQ_U64(test, ask(114, list_body), bytes);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND_BLOB), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_PART), 1);
    CHECK(test, stored_as(hash, bytes, IO_STORED_OK, IO_SOURCE_PARTS));
    CHECK_EQ_U64(test, ask(115, list_body), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND_BLOB), 1);
}

static void t_only_a_failed_send_of_the_blob_conn_forgets_it(ctest_t *test) {
    uint8_t hash[SHA256_BYTES];
    CHECK(test, open_big(true));
    (void)list_and_store(test, hash);
    CHECK_EQ_U64(test, ask(113, list_body), 0);
    CHECK(test, closed_as(113, HTTP_CLOSED_SENT));
    CHECK(test, closed_as(113, HTTP_CLOSED_PEER_GONE));
    CHECK(test, closed_as(114, HTTP_CLOSED_SEND_FAILED));
    CHECK_EQ_U64(test, kept()->rows[0].phase, MCPSERVE_KEPT_STORED);
    CHECK_EQ_U64(test, kept()->failed, 0);
    CHECK_EQ_U64(test, ask(115, list_body), 0);
}

static void t_a_store_of_other_bytes_is_never_sent(ctest_t *test) {
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = 0;
    CHECK(test, open_big(true));
    bytes = list_twice(test, hash);
    CHECK(test, stored_as(hash, bytes + 1u, IO_STORED_OK, IO_SOURCE_PARTS));
    CHECK_EQ_U64(test, ask(113, list_body), bytes);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND_BLOB), 0);
    CHECK(test, open_big(true));
    bytes = list_twice(test, hash);
    hash[SHA256_BYTES - 1u] ^= OTHER_BYTE;
    CHECK(test, stored_as(hash, bytes, IO_STORED_OK, IO_SOURCE_PARTS));
    CHECK_EQ_U64(test, ask(113, list_body), bytes);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND_BLOB), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_PART), 0);
}

static void t_a_failed_store_answers_inline_and_streams_no_more(ctest_t *test) {
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = 0;
    CHECK(test, open_big(true));
    bytes = list_twice(test, hash);
    CHECK(test, stored_as(hash, bytes, IO_STORED_DISK, IO_SOURCE_PARTS));
    CHECK_EQ_U64(test, kept()->failed, 1);
    for (uint64_t conn = 113; conn < 116; conn++) {
        CHECK_EQ_U64(test, ask(conn, list_body), bytes);
        CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_PART), 0);
        CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND_BLOB), 0);
    }
}

static void t_without_a_stored_record_every_answer_stays_inline(ctest_t *test) {
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = 0;
    CHECK(test, open_big(true));
    bytes = list_twice(test, hash);
    for (uint64_t conn = 113; conn < 116; conn++) {
        CHECK_EQ_U64(test, ask(conn, list_body), bytes);
        CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_PART), 0);
        CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND_BLOB), 0);
    }
}

static bool started_again(void) {
    ev_started started = {2};
    return mcpserve_bench_fold(EV_KIND_STARTED, &started, sizeof started) == EVTEST_OK;
}

static void t_a_start_forgets_answers_not_yet_stored(ctest_t *test) {
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = 0;
    CHECK(test, open_big(true));
    bytes = list_twice(test, hash);
    CHECK(test, started_again());
    CHECK_EQ_U64(test, kept()->rows[0].phase, MCPSERVE_KEPT_FREE);
    CHECK_EQ_U64(test, ask(113, list_body), bytes);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_PART), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND_BLOB), 0);
    CHECK_EQ_U64(test, nth_note(0).how, MCPSERVE_KEPT_SEEN);
}

static void t_a_start_keeps_a_stored_answer(ctest_t *test) {
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = 0;
    CHECK(test, open_big(true));
    bytes = list_and_store(test, hash);
    CHECK_EQ_U64(test, ask(113, list_body), 0);
    CHECK(test, started_again());
    CHECK_EQ_U64(test, kept()->rows[0].phase, MCPSERVE_KEPT_STORED);
    CHECK_EQ_U64(test, kept()->rows[0].conn, 0);
    CHECK_EQ_U64(test, ask(114, list_body), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_PART), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND_BLOB), 1);
    CHECK_EQ_U64(test, nth_note(0).bytes, bytes);
}

static bool fold_note(const uint8_t *hash, uint32_t bytes, uint8_t how) {
    mcpserve_answer_kept note;
    memset(&note, 0, sizeof note);
    note.conn = 111;
    note.bytes = bytes;
    note.how = how;
    memcpy(note.hash, hash, sizeof note.hash);
    return mcpserve_bench_fold(BENCH_ANSWER_KEPT, &note, sizeof note) == EVTEST_OK;
}

static bool restart_with_store_of(const uint8_t *hash, uint32_t bytes) {
    if (!fold_note(hash, bytes, MCPSERVE_KEPT_SEEN) || !fold_note(hash, bytes, MCPSERVE_KEPT_STREAMED)) return false;
    return stored_as(hash, bytes, IO_STORED_OK, IO_SOURCE_PARTS) && started_again();
}

static void t_a_changed_menu_after_a_start_is_sent_and_stored_anew(ctest_t *test) {
    uint8_t old_hash[SHA256_BYTES];
    uint8_t hash[SHA256_BYTES];
    uint32_t old_bytes = 0;
    uint32_t bytes = 0;
    CHECK(test, open_big(true));
    old_bytes = list_and_store(test, old_hash);
    CHECK(test, open_big_as(true, 't'));
    CHECK(test, restart_with_store_of(old_hash, old_bytes));
    CHECK_EQ_U64(test, kept()->rows[0].phase, MCPSERVE_KEPT_STORED);
    bytes = ask(113, list_body);
    CHECK(test, bytes >= MCPSERVE_KEPT_LEAST && sha256_of(answer, bytes, hash));
    CHECK(test, memcmp(hash, old_hash, sizeof hash) != 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND_BLOB), 0);
    CHECK_EQ_U64(test, nth_note(0).how, MCPSERVE_KEPT_SEEN);
    CHECK_EQ_U64(test, ask(114, list_body), bytes);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_PART), 1);
    CHECK_EQ_U64(test, nth_note(0).how, MCPSERVE_KEPT_STREAMED);
}

static void t_a_blob_missing_after_a_start_is_answered_inline_and_stored_again(ctest_t *test) {
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = 0;
    CHECK(test, open_big(true));
    bytes = list_and_store(test, hash);
    CHECK(test, started_again());
    CHECK_EQ_U64(test, ask(113, list_body), 0);
    CHECK(test, closed_as(113, HTTP_CLOSED_SEND_FAILED));
    CHECK_EQ_U64(test, kept()->rows[0].phase, MCPSERVE_KEPT_ONCE);
    CHECK_EQ_U64(test, kept()->failed, 1);
    CHECK_EQ_U64(test, ask(114, list_body), bytes);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND_BLOB), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_PART), 1);
    CHECK(test, stored_as(hash, bytes, IO_STORED_OK, IO_SOURCE_PARTS));
    CHECK_EQ_U64(test, ask(115, list_body), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND_BLOB), 1);
}

static void t_small_answers_and_unwired_benches_stream_nothing(ctest_t *test) {
    CHECK(test, open_big(true));
    CHECK(test, ask(111, initialize_body) > 0u);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_ANSWER_KEPT), 0);
    CHECK(test, open_big(false));
    CHECK(test, ask(111, list_body) >= MCPSERVE_KEPT_LEAST);
    CHECK(test, ask(112, list_body) >= MCPSERVE_KEPT_LEAST);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_BLOB_PART), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_ANSWER_KEPT), 0);
}

static void t_a_stored_record_of_a_driver_or_unknown_answer_is_not_kept(ctest_t *test) {
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = 0;
    CHECK(test, open_big(true));
    bytes = list_twice(test, hash);
    CHECK(test, stored_as(hash, bytes, IO_STORED_OK, IO_SOURCE_DRIVER));
    CHECK_EQ_U64(test, kept()->rows[0].phase, MCPSERVE_KEPT_STREAMING);
    CHECK_EQ_U64(test, ask(113, list_body), bytes);
    hash[0] ^= OTHER_BYTE;
    CHECK(test, stored_as(hash, bytes, IO_STORED_OK, IO_SOURCE_PARTS));
    CHECK_EQ_U64(test, kept()->rows[1].phase, MCPSERVE_KEPT_FREE);
    CHECK_EQ_U64(test, kept()->next, 1);
}

static void t_at_most_sixteen_answers_are_kept(ctest_t *test) {
    mcpserve_answer_kept note;
    CHECK(test, open_big(true));
    memset(&note, 0, sizeof note);
    note.bytes = MCPSERVE_KEPT_LEAST;
    note.how = MCPSERVE_KEPT_SEEN;
    for (uint8_t nth = 1; nth <= KEPT_ONE_MORE; nth++) {
        note.hash[0] = nth;
        CHECK_EQ_U64(test, mcpserve_bench_fold(BENCH_ANSWER_KEPT, &note, sizeof note), EVTEST_OK);
    }
    CHECK_EQ_U64(test, kept()->rows[0].stream, stream_of(note.hash));
    for (uint32_t index = 0; index < MCPSERVE_KEPT_ROWS; index++) {
        CHECK_EQ_U64(test, kept()->rows[index].phase, MCPSERVE_KEPT_ONCE);
    }
    CHECK_EQ_U64(test, kept()->next, 1);
}

CTEST_SUITE("mcpserve_keep",
            {"the_first_sighting_is_only_noted", t_the_first_sighting_is_only_noted},
            {"the_second_sighting_is_sent_inline_and_streamed", t_the_second_sighting_is_sent_inline_and_streamed},
            {"one_off_answers_never_reach_the_store", t_one_off_answers_never_reach_the_store},
            {"a_stored_answer_is_sent_as_its_blob", t_a_stored_answer_is_sent_as_its_blob},
            {"a_refused_blob_is_answered_inline_and_stored_again", t_a_refused_blob_is_answered_inline_and_stored_again},
            {"only_a_failed_send_of_the_blob_conn_forgets_it", t_only_a_failed_send_of_the_blob_conn_forgets_it},
            {"a_store_of_other_bytes_is_never_sent", t_a_store_of_other_bytes_is_never_sent},
            {"a_failed_store_answers_inline_and_streams_no_more", t_a_failed_store_answers_inline_and_streams_no_more},
            {"without_a_stored_record_every_answer_stays_inline", t_without_a_stored_record_every_answer_stays_inline},
            {"a_start_forgets_answers_not_yet_stored", t_a_start_forgets_answers_not_yet_stored},
            {"a_start_keeps_a_stored_answer", t_a_start_keeps_a_stored_answer},
            {"a_changed_menu_after_a_start_is_sent_and_stored_anew", t_a_changed_menu_after_a_start_is_sent_and_stored_anew},
            {"a_blob_missing_after_a_start_is_stored_again", t_a_blob_missing_after_a_start_is_answered_inline_and_stored_again},
            {"small_answers_and_unwired_benches_stream_nothing", t_small_answers_and_unwired_benches_stream_nothing},
            {"a_stored_record_of_a_driver_or_unknown_answer_is_not_kept",
             t_a_stored_record_of_a_driver_or_unknown_answer_is_not_kept},
            {"at_most_sixteen_answers_are_kept", t_at_most_sixteen_answers_are_kept})
