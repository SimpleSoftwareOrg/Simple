#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/screens/book/screens_ask/tests/screens_ask_bench.h"

enum { ASK_ROOM = CALL_ARGS_MAX + 1, HEAD_BYTES = 9, END_BYTES = 2, STORED_WHOLE = SCREENBOOK_STORE_BYTES / SCREENBOOK_TEXT_BYTES };

static char asking[ASK_ROOM];
static char document[SCREENBOOK_TEXT_BYTES + 64];

static void write_document(uint32_t bytes, const char *piece) {
    uint32_t length = (uint32_t)strlen(piece);
    uint32_t place = HEAD_BYTES;
    memcpy(document, "{\"row\":[\"", HEAD_BYTES);
    for (; place + length + END_BYTES + 1 <= bytes; place += length) memcpy(document + place, piece, length);
    while (place + END_BYTES + 1 < bytes) document[place++] = 'x';
    memcpy(document + place, "\"]}", END_BYTES + 2);
}

static bool ask_as_text(const char *name) {
    int head = snprintf(asking, sizeof asking, "{\"kind\":\"block\",\"name\":\"%s\",\"reason\":\"a\",\"document\":\"", name);
    if (head < 0) return false;
    size_t place = (size_t)head;
    for (const char *byte = document; *byte != 0; byte++) {
        if (place + 5 > sizeof asking) return false;
        if (*byte == '"' || *byte == '\\') asking[place++] = '\\';
        asking[place++] = *byte;
    }
    memcpy(asking + place, "\"}", 3);
    return true;
}

static const char *ask_as_object(const char *name, uint32_t made_from) {
    int length = snprintf(asking, sizeof asking, "{\"kind\":\"block\",\"name\":\"%s\",\"reason\":\"a\",\"made_from\":%u,\"document\":%s}", name,
                          (unsigned)made_from, document);
    return length > 0 && (size_t)length < sizeof asking ? asking : "";
}

static bool holds(uint32_t number, const char *text) {
    screenbook_found found;
    return screenbook_a_version(screens_bench_book(), number, &found) && core_str_eq(found.text, core_str_from_cstr(text));
}

static void t_the_largest_document_goes_in_with_its_escapes(ctest_t *test) {
    static const char *const pieces[] = {"\\\\", "\\\"", "\xD0\x96", "\\u000a"};
    CHECK(test, screens_bench_reset());
    for (uint32_t index = 0; index < sizeof pieces / sizeof pieces[0]; index++) {
        write_document(SCREENBOOK_TEXT_BYTES, pieces[index]);
        CHECK_EQ_U64(test, strlen(document), SCREENBOOK_TEXT_BYTES);
        CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, ask_as_object("month", 0), "of the block month is stored."));
        CHECK(test, holds(index + 1, document));
    }
    write_document(SCREENBOOK_TEXT_BYTES + 1, "a");
    CHECK(test, screens_bench_refused(SCREENS_TOOL_TRY, ask_as_object("month", 0), "longer than 32768 bytes"));
}

static void t_as_a_text_it_goes_in_with_two_quotes_in_three(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    write_document(SCREENBOOK_TEXT_BYTES, "\",\"");
    CHECK(test, ask_as_text("month"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, asking, "Try 1"));
    CHECK(test, holds(1, document));
    write_document(SCREENBOOK_TEXT_BYTES + 1, "\",\"");
    CHECK(test, ask_as_text("month"));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_TRY, asking, "longer than 32768 bytes"));
}

static void t_a_long_one_is_shown_in_two_parts(ctest_t *test) {
    static char part[SCREENBOOK_TEXT_BYTES * 2];
    char next[64];
    CHECK(test, screens_bench_reset());
    write_document(SCREENBOOK_TEXT_BYTES, "\xD0\x96");
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, ask_as_object("month", 0), "Try 1"));
    const char *reply = screens_bench_ask(SCREENS_TOOL_SHOW, "{\"number\":1}");
    CHECK(test, screens_bench_says(reply, "This is a part, bytes 0 to 29999 of 32768. The next part: the same call with from 29999"));
    if (!screens_bench_says(reply, "\n\n")) return;
    (void)snprintf(part, sizeof part, "%s", strstr(reply, "\n\n") + 2);
    (void)snprintf(next, sizeof next, "{\"number\":1,\"from\":%u}", (unsigned)strlen(part));
    reply = screens_bench_ask(SCREENS_TOOL_SHOW, next);
    CHECK(test, screens_bench_says(reply, "bytes 29999 to 32768 of 32768. It is the last one"));
    if (!screens_bench_says(reply, "\n\n")) return;
    strcat(part, strstr(reply, "\n\n") + 2);
    CHECK(test, strcmp(part, document) == 0);
    CHECK(test, screens_bench_refused(SCREENS_TOOL_SHOW, "{\"number\":1,\"from\":30000}", "from is a number the part before gave"));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_SHOW, "{\"number\":1,\"from\":32768}", "from is a number the part before gave"));
}

static uint32_t fill_store(void) {
    char name[16];
    char keep[80];
    write_document(SCREENBOOK_TEXT_BYTES, "a");
    for (uint32_t number = 1; number <= STORED_WHOLE; number++) {
        (void)snprintf(name, sizeof name, "b%u", (unsigned)number);
        (void)snprintf(keep, sizeof keep, "{\"number\":%u,\"confirm\":true,\"seen\":0}", (unsigned)number);
        if (!screens_bench_done(SCREENS_TOOL_TRY, ask_as_object(name, 0), "Try ") || !screens_bench_done(SCREENS_TOOL_KEEP, keep, "Done.")) return number - 1;
    }
    return STORED_WHOLE;
}

static void t_a_full_store_says_what_to_drop(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    CHECK_EQ_U64(test, fill_store(), STORED_WHOLE);
    write_document(100, "a");
    CHECK(test, screens_bench_refused(SCREENS_TOOL_TRY, ask_as_object("b1", 1), "the store of the screens is full, 4194304 of 4194304 bytes"));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_DROP, "{\"number\":1}", "stands now. Go back with undo first."));
    CHECK(test, screens_bench_done(SCREENS_TOOL_UNDO, "{\"kind\":\"block\",\"name\":\"b1\"}", "Done."));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_TRY, ask_as_object("b2", 2), "\n1 | an earlier version of the block b1 | 2026-12-29 | 32768 bytes"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_DROP, "{\"number\":1}", "undo cannot go back to it any more"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, ask_as_object("b2", 2), "Try "));
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_BLOCK, "b2"), 2);
}

static void t_the_oldest_try_is_named_when_it_leaves(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    write_document(100, "a");
    for (uint32_t number = 1; number <= SCREENBOOK_TRIES; number++) {
        CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, ask_as_object("month", 0), "Try "));
        CHECK(test, !screens_bench_says(screens_bench_ask(SCREENS_TOOL_LIST, "{}"), "had to leave"));
    }
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, ask_as_object("month", 0), "so the oldest had to leave: try 1 of the block month."));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_SHOW, "{\"number\":1}", "no such number"));
}

static void t_a_line_break_counts_six_bytes_in_an_object_and_two_in_a_text(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    write_document(SCREENBOOK_TEXT_BYTES / 2, "\\n");
    CHECK(test, screens_bench_refused(SCREENS_TOOL_TRY, ask_as_object("month", 0), "longer than 32768 bytes"));
    CHECK(test, ask_as_text("month"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, asking, "Try 1"));
    CHECK(test, holds(1, document));
}

CTEST_SUITE("screens_ask_full", {"the_largest_document_goes_in_with_its_escapes", t_the_largest_document_goes_in_with_its_escapes},
            {"as_a_text_it_goes_in_with_two_quotes_in_three", t_as_a_text_it_goes_in_with_two_quotes_in_three},
            {"a_line_break_counts_six_bytes_in_an_object_and_two_in_a_text", t_a_line_break_counts_six_bytes_in_an_object_and_two_in_a_text},
            {"a_long_one_is_shown_in_two_parts", t_a_long_one_is_shown_in_two_parts},
            {"a_full_store_says_what_to_drop", t_a_full_store_says_what_to_drop},
            {"the_oldest_try_is_named_when_it_leaves", t_the_oldest_try_is_named_when_it_leaves})
