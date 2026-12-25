#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/worknote/tests/worknote_kit.h"

#define TWO "{\"what\":\"a\",\"why\":\"b\""
#define CLAIM "{\"says\":\"a\",\"quote\":\"b\",\"source\":\"c@1234567\"}"

enum { LARGE_FILE = 1048576 };

typedef struct limit {
    kit_frame form;
    worknote_field field;
} limit;

static worknote_reader reader;
static worknote note;
static kit_text file;
static char large[LARGE_FILE];

static bool good(const limit *edge, uint32_t times) {
    return worknote_read(&reader, worknote_kit_framed(&file, &edge->form, times), &note).fault == WORKNOTE_GOOD;
}

static bool refused(const limit *edge, uint32_t times, worknote_fault fault) {
    worknote_refusal refusal = worknote_read(&reader, worknote_kit_framed(&file, &edge->form, times), &note);
    return refusal.fault == fault && refusal.field == edge->field;
}

static void t_what_holds_1000_bytes(ctest_t *test) {
    static const limit edge = {{"{\"why\":\"b\",\"what\":\"", "x", "\"}"}, WORKNOTE_WHAT};
    CHECK(test, good(&edge, 1000));
    CHECK_EQ_U64(test, note.what.length, 1000);
    CHECK(test, refused(&edge, 1001, WORKNOTE_TOO_LONG));
}

static void t_why_holds_1000_bytes(ctest_t *test) {
    static const limit edge = {{"{\"what\":\"a\",\"why\":\"", "x", "\"}"}, WORKNOTE_WHY};
    CHECK(test, good(&edge, 1000));
    CHECK_EQ_U64(test, note.why.length, 1000);
    CHECK(test, refused(&edge, 1001, WORKNOTE_TOO_LONG));
}

static void t_bytes_count_and_not_signs(ctest_t *test) {
    static const limit edge = {{"{\"what\":\"a\",\"why\":\"", "\xC3\xA9", "\"}"}, WORKNOTE_WHY};
    CHECK(test, good(&edge, 500));
    CHECK_EQ_U64(test, note.why.length, 1000);
    CHECK(test, refused(&edge, 501, WORKNOTE_TOO_LONG));
}

static void t_short_texts_hold_300_bytes(ctest_t *test) {
    static const limit rejected = {{TWO ",\"rejected\":[\"", "x", "\"]}"}, WORKNOTE_REJECTED};
    static const limit says = {{TWO ",\"claims\":[{\"quote\":\"b\",\"source\":\"c@1234567\",\"says\":\"", "x", "\"}]}"}, WORKNOTE_SAYS};
    static const limit quote = {{TWO ",\"claims\":[{\"says\":\"a\",\"source\":\"c@1234567\",\"quote\":\"", "x", "\"}]}"}, WORKNOTE_QUOTE};
    static const limit source = {{TWO ",\"claims\":[{\"says\":\"a\",\"quote\":\"b\",\"source\":\"", "x", "@0123456789abcdef\"}]}"}, WORKNOTE_SOURCE};
    CHECK(test, good(&rejected, 300));
    CHECK_EQ_U64(test, note.rejected[0].length, 300);
    CHECK(test, refused(&rejected, 301, WORKNOTE_TOO_LONG));
    CHECK(test, good(&says, 300));
    CHECK_EQ_U64(test, note.claims[0].says.length, 300);
    CHECK(test, refused(&says, 301, WORKNOTE_TOO_LONG));
    CHECK(test, good(&quote, 300));
    CHECK_EQ_U64(test, note.claims[0].quote.length, 300);
    CHECK(test, refused(&quote, 301, WORKNOTE_TOO_LONG));
    CHECK(test, good(&source, 283));
    CHECK_EQ_U64(test, note.claims[0].source.length, 300);
    CHECK(test, refused(&source, 284, WORKNOTE_TOO_LONG));
}

static void t_six_are_rejected_and_three_claimed(ctest_t *test) {
    static const limit rejected = {{TWO ",\"rejected\":[\"c\"", ",\"c\"", "]}"}, WORKNOTE_REJECTED};
    static const limit claims = {{TWO ",\"claims\":[" CLAIM, "," CLAIM, "]}"}, WORKNOTE_CLAIMS};
    CHECK(test, good(&rejected, 5));
    CHECK_EQ_U64(test, note.rejected_count, 6);
    CHECK_EQ_U64(test, note.rejected[5].length, 1);
    CHECK(test, refused(&rejected, 6, WORKNOTE_TOO_MANY));
    CHECK(test, good(&claims, 2));
    CHECK_EQ_U64(test, note.claim_count, 3);
    CHECK_EQ_STR(test, note.claims[2].source.bytes, "c@1234567");
    CHECK(test, refused(&claims, 3, WORKNOTE_TOO_MANY));
}

static void t_the_file_holds_8192_bytes(ctest_t *test) {
    static const limit edge = {{TWO "}", " ", ""}, WORKNOTE_WHOLE};
    worknote_refusal refusal;
    CHECK(test, good(&edge, 8170));
    CHECK_EQ_U64(test, core_buf_len(&file.buf), 8192);
    CHECK(test, refused(&edge, 8171, WORKNOTE_TOO_LONG));
    memset(large, 'x', sizeof large);
    refusal = worknote_read(&reader, (core_str_t){large, sizeof large}, &note);
    CHECK(test, refusal.fault == WORKNOTE_TOO_LONG && refusal.field == WORKNOTE_WHOLE);
}

CTEST_SUITE("worknote_limit", {"what_holds_1000_bytes", t_what_holds_1000_bytes},
            {"why_holds_1000_bytes", t_why_holds_1000_bytes},
            {"bytes_count_and_not_signs", t_bytes_count_and_not_signs},
            {"short_texts_hold_300_bytes", t_short_texts_hold_300_bytes},
            {"six_are_rejected_and_three_claimed", t_six_are_rejected_and_three_claimed},
            {"the_file_holds_8192_bytes", t_the_file_holds_8192_bytes})
