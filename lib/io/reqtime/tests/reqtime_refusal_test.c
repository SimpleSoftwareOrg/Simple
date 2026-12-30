#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/reqtime/tests/reqtime_kit.h"

enum { ANSWER_BYTES = 512 };

static const char ASKED[] = "POST /mcp HTTP/1.1\r\nHost: a\r\n\r\n{}";
static const char REFUSAL[] = "HTTP/1.1 200 OK\r\ncontent-length: 9\r\n\r\n{\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"%s\"}],\"isError\":true}}";

static uint8_t run_pieces(const char *answer, size_t len, size_t cut, bool retry_first) {
    const timerow *row;
    reqtime_kit_times.store.held = 0;
    reqtime_accepted(reqtime_kit_line, 0);
    reqtime_kit_take(0, ASKED);
    reqtime_sending(reqtime_kit_line, 0, (core_str_t){answer, cut});
    if (retry_first && cut < len) reqtime_sending(reqtime_kit_line, 0, (core_str_t){answer, cut});
    reqtime_sent(reqtime_kit_line, 0, (core_str_t){answer, cut});
    if (cut < len) {
        reqtime_sending(reqtime_kit_line, 0, (core_str_t){answer + cut, len - cut});
        reqtime_sent(reqtime_kit_line, 0, (core_str_t){answer + cut, len - cut});
    }
    row = reqtime_kit_close(0);
    if (row == NULL || (cut >= 12u && row->status != 200)) return UINT8_MAX;
    return row->failed;
}

static uint8_t run_by_byte(const char *answer, size_t len) {
    const timerow *row;
    reqtime_kit_times.store.held = 0;
    reqtime_accepted(reqtime_kit_line, 0);
    reqtime_kit_take(0, ASKED);
    for (size_t index = 0; index < len; index++) {
        reqtime_sending(reqtime_kit_line, 0, (core_str_t){answer + index, 1});
        reqtime_sent(reqtime_kit_line, 0, (core_str_t){answer + index, 1});
    }
    row = reqtime_kit_close(0);
    return row == NULL ? UINT8_MAX : row->failed;
}

static uint32_t mismatches_for(const char *answer, size_t len, uint8_t expected) {
    uint32_t wrong = run_pieces(answer, len, len, false) != expected ? 1u : 0u;
    for (size_t cut = 1; cut < len; cut++) {
        wrong += run_pieces(answer, len, cut, false) != expected ? 1u : 0u;
        wrong += run_pieces(answer, len, cut, true) != expected ? 1u : 0u;
    }
    wrong += run_by_byte(answer, len) != expected ? 1u : 0u;
    return wrong;
}

static uint32_t check_list(ctest_t *test, const char *const *words, size_t count, uint8_t expected) {
    static char answer[ANSWER_BYTES];
    uint32_t wrong = 0;
    for (size_t index = 0; index < count; index++) {
        const int bytes = snprintf(answer, sizeof answer, REFUSAL, words[index]);
        CHECK(test, bytes > 0 && (size_t)bytes < sizeof answer);
        if (bytes > 0 && (size_t)bytes < sizeof answer) wrong += mismatches_for(answer, (size_t)bytes, expected);
    }
    return wrong;
}

static void t_caller_refusals_match_at_every_byte_cut(ctest_t *test) {
    static const char *const callers[] = {
        "Invalid: malformed JSON arguments.", "Bad argument system: it must be a string.", "Not found: there is no case 7.", "Refused: caller not permitted.",
        "Refused: only owners can open a case; nothing was changed.", "Refused: only an owner can do this. Nothing changed.",
        "Refused: only an owner can add, change or remove people.", "Refused: you may not do this; nothing was shown or changed.",
        "Refused: the sign-in has expired or is not valid yet. Sign in again, then retry.",
        "Refused: this is done only on the page. Nothing changed.", "Refused: this is for people with the right \\\"guests\\\". Ask an owner.",
        "Refused: changing this needs the right \\\"bank\\\" to change. Nothing changed. Ask an owner.",
        "You are not on the people list. Ask an owner.", "Not for this login."};
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK_EQ_U64(test, check_list(test, callers, sizeof callers / sizeof callers[0], 0), 0);
    CHECK(test, reqtime_kit_end());
}

static void t_our_failures_match_at_every_byte_cut(ctest_t *test) {
    static const char *const ours[] = {
        "The server did not finish this call in time.", "Refused: the list is full.", "the change could not be recorded",
        "the note says: Not found: there is no case 7.", "", "Not",
        "Refused: the sign-in carries no usable email address.", "Refused: the sign-in email cannot be used here.",
        "Refused: this sign-in email is reserved for a service.",
        "Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.",
        "Refused: nobody has decided yet who may use this. Nothing changed.",
        "Refused: this server does not check who calls, so it answers only questions. Nothing changed.",
        "Refused: this service token may not use this action.",
        "Refused: this service token is not allowed here.",
        "Refused: you are not on the people list and could not be added; ask an owner to add you."};
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK_EQ_U64(test, check_list(test, ours, sizeof ours / sizeof ours[0], 1), 0);
    CHECK(test, reqtime_kit_end());
}

static uint8_t failed_with(ctest_t *test, const char *words, bool in_two_buffers) {
    static char answer[ANSWER_BYTES];
    const int bytes = snprintf(answer, sizeof answer, REFUSAL, words);
    const size_t cut = in_two_buffers && bytes > 16 ? (size_t)bytes - 16u : (size_t)(bytes > 0 ? bytes : 0);
    CHECK(test, bytes > 0 && (size_t)bytes < sizeof answer);
    return bytes > 0 && (size_t)bytes < sizeof answer ? run_pieces(answer, (size_t)bytes, cut, false) : UINT8_MAX;
}

static void t_our_own_fault_and_words_nobody_knows_are_failures(ctest_t *test) {
    static const char *const words[] = {
        "The server did not finish this call in time. Whether it took effect is unknown; check before trying again.",
        "Refused: the list of payment requests is full (2048); nothing changed.", "the change could not be recorded", "the bank tools are not available.",
        "Refused: the figures could not be computed; nothing changed.", "Refused: the server cannot check sign-ins right now. Try again in a minute.",
        "Refused: this service token may not use this action.", "Refused: this service token is not allowed here.",
        "the note says: Not found: there is no case 7.", "", "Not"};
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        CHECK_EQ_U64(test, failed_with(test, words[index], false), 1);
        CHECK_EQ_U64(test, failed_with(test, words[index], true), 1);
    }
    CHECK(test, reqtime_kit_end());
}

static void t_overlapping_and_long_refusals_match_at_every_byte_cut(ctest_t *test) {
    static const char overlap[] = "HTTP/1.1 200 OK\r\ncontent-length: 9\r\n\r\n{\"type\":\"text\",\"type\":\"text\",\"text\":\"Invalid: x\",\"isError\":true}";
    static const char upper[] = "HTTP/1.1 200 OK\r\ncontent-length: 9\r\n\r\n{\"TYPE\":\"TEXT\",\"TEXT\":\"NOT FOUND: x\",\"isError\":true}";
    static const char second[] =
        "HTTP/1.1 200 OK\r\ncontent-length: 9\r\n\r\n{\"type\":\"text\",\"text\":\"oops\",\"type\":\"text\",\"text\":\"Invalid: x\",\"isError\":true}";
    static const char far_tail[] =
        "HTTP/1.1 200 OK\r\ncontent-length: 9\r\n\r\n{\"type\":\"text\",\"text\":\"Invalid: "
        "01234567890123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789\",\"isError\":true}";
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    CHECK_EQ_U64(test, mismatches_for(overlap, sizeof overlap - 1u, 0) + mismatches_for(upper, sizeof upper - 1u, 0), 0);
    CHECK_EQ_U64(test, mismatches_for(second, sizeof second - 1u, 1) + mismatches_for(far_tail, sizeof far_tail - 1u, 0), 0);
    CHECK(test, reqtime_kit_end());
}

CTEST_SUITE("reqtime_refusal",
            {"caller_refusals_match_at_every_byte_cut", t_caller_refusals_match_at_every_byte_cut},
            {"our_failures_match_at_every_byte_cut", t_our_failures_match_at_every_byte_cut},
            {"our_own_fault_and_words_nobody_knows_are_failures", t_our_own_fault_and_words_nobody_knows_are_failures},
            {"overlapping_and_long_refusals_match_at_every_byte_cut", t_overlapping_and_long_refusals_match_at_every_byte_cut})
