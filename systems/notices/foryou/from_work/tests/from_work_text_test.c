#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/notices/foryou/from_work/tests/from_work_kit.h"

enum { GREEK_BYTES = 200, ASCII_OVER = NOTICE_TITLE_MOST + 1, WORDS_OVER = NOTICE_WORDS_MOST + 1 };

static from_work_kit_seen seen;
static from_work_fact work;
static char greek_title[GREEK_BYTES];
static char ascii_exact[NOTICE_TITLE_MOST];
static char ascii_over[ASCII_OVER];
static char emoji_title[100];
static char bad_tail_title[200];
static char long_reason[WORDS_OVER];

static bool valid_utf8(ev_bytes part) {
    size_t place = 0;
    while (place < part.len) {
        size_t span = json_utf8_seq_len(part.bytes + place, part.len - place);
        if (span == 0) return false;
        place += span;
    }
    return true;
}

static void check_exact(ctest_t *test, const from_work_fact *fact, uint16_t kind, const char *want_words) {
    from_work_kit_reset(&seen);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(fact, &seen.out), &seen));
    CHECK_EQ_U64(test, seen.raise.kind, kind);
    CHECK(test, from_work_kit_part_eq(seen.texts.words, want_words));
}

static void check_live_variants(ctest_t *test) {
    work = from_work_kit_base(FROM_WORK_FACT_LIVE_ONLY_FOR_YOU);
    check_exact(test, &work, NOTICE_KIND_LIVE_ONLY_FOR_YOU,
                "Live, only for you. See it in Calendar. Nobody else has it yet. "
                "to more people starts 10% then everybody after a day with good figures; "
                "send back switches it off for you; ask leaves it on.");
    work.place_state = FROM_WORK_PLACE_COPY;
    work.copy_reason = core_str_from_cstr("shared total");
    check_exact(test, &work, NOTICE_KIND_LIVE_ONLY_FOR_YOU,
                "Ready to try on a copy. This cannot be on for you alone. shared total. "
                "You see it on a copy of the data; what you do there is not real. "
                "to more people starts with a part of the users; send back returns it to the work; "
                "ask keeps the question open. App: Calendar.");
    work.place_state = FROM_WORK_PLACE_UNKNOWN;
    work.copy_reason = (core_str_t){NULL, 0};
    check_exact(test, &work, NOTICE_KIND_LIVE_ONLY_FOR_YOU,
                "Ready for your last look. Where it runs is not known. "
                "to more people moves it forward; send back returns it to the work; "
                "ask keeps the question open. App: Calendar.");
}

static void check_unknown_end_and_priority(ctest_t *test) {
    work = from_work_kit_base(FROM_WORK_FACT_EXAMPLES_TO_CONFIRM);
    work.wait_mode = FROM_WORK_WAIT_UNKNOWN;
    work.until_s = 0;
    check_exact(test, &work, NOTICE_KIND_EXAMPLES_TO_CONFIRM,
                "Examples to confirm: 3. End of wait: not known. Without an answer the examples stay marked \"not confirmed\".");
    CHECK(test, (seen.raise.facts & NOTICE_FACT_UNTIL_NOT_KNOWN) != 0);
    work = from_work_kit_base(FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT);
    work.count = 1;
    work.wait_mode = FROM_WORK_WAIT_UNKNOWN;
    work.until_s = 0;
    check_exact(test, &work, NOTICE_KIND_MOCKUPS_TO_LOOK_AT,
                "Mockups to look at: 1 variant. End of wait: not known. "
                "Without an answer the first variant is built and marked \"nobody has looked\".");
    work = from_work_kit_base(FROM_WORK_FACT_PRIORITY_SET);
    check_exact(test, &work, NOTICE_KIND_PRIORITY_SET,
                "Priority set by an agent: from low to high. Reason: blocks export.");
}

static void check_agent_variants(ctest_t *test) {
    work = from_work_kit_base(FROM_WORK_FACT_AGENT_QUESTION);
    work.wait_seconds = 2 * FROM_WORK_DAY_S;
    check_exact(test, &work, NOTICE_KIND_AGENT_QUESTION,
                "Question of an agent. Proposed: use option two. Waits 2 days. Without an answer: option two is taken.");
    work.wait_seconds = FROM_WORK_MINUTE_S;
    check_exact(test, &work, NOTICE_KIND_AGENT_QUESTION,
                "Question of an agent. Proposed: use option two. Waits 1 minute. Without an answer: option two is taken.");
    work.wait_seconds = 45;
    check_exact(test, &work, NOTICE_KIND_AGENT_QUESTION,
                "Question of an agent. Proposed: use option two. Waits 45 seconds. Without an answer: option two is taken.");
    work.wait_seconds = 0;
    check_exact(test, &work, NOTICE_KIND_AGENT_QUESTION,
                "Question of an agent. Proposed: use option two. Waits until the set time. Without an answer: option two is taken.");
    work.wait_mode = FROM_WORK_WAIT_FOREVER;
    work.until_s = 0;
    work.wait_seconds = 0;
    check_exact(test, &work, NOTICE_KIND_AGENT_QUESTION,
                "Question of an agent. Proposed: use option two. Waits until you answer. Without an answer: option two is taken.");
    CHECK_EQ_U64(test, seen.raise.until_s, 0);
    CHECK_EQ_U64(test, seen.raise.facts & NOTICE_FACT_UNTIL_NOT_KNOWN, 0);
    work.wait_mode = FROM_WORK_WAIT_UNKNOWN;
    check_exact(test, &work, NOTICE_KIND_AGENT_QUESTION,
                "Question of an agent. Proposed: use option two. Wait length: not known. Without an answer: option two is taken.");
    CHECK(test, (seen.raise.facts & NOTICE_FACT_UNTIL_NOT_KNOWN) != 0);
}

static void check_item_variants(ctest_t *test) {
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    check_exact(test, &work, NOTICE_KIND_DONE, "Done.");
    work = from_work_kit_base(FROM_WORK_FACT_WENT_LIVE);
    check_exact(test, &work, NOTICE_KIND_WENT_LIVE, "Live for everyone.");
    work = from_work_kit_base(FROM_WORK_FACT_FAILED_HANDLED);
    check_exact(test, &work, NOTICE_KIND_FAILED_HANDLED, "Failed: import step. Now: tried again.");
    work.handling = FROM_WORK_HANDLE_WAITS;
    check_exact(test, &work, NOTICE_KIND_FAILED_HANDLED, "Failed: import step. Now: waits.");
    work.handling = FROM_WORK_HANDLE_GIVEN_BACK;
    check_exact(test, &work, NOTICE_KIND_FAILED_HANDLED, "Failed: import step. Now: given back.");
}

static void t_no_entry_has_choices_of_its_own(ctest_t *test) {
    for (int kind = FROM_WORK_FACT_LIVE_ONLY_FOR_YOU; kind <= FROM_WORK_FACT_FAILED_HANDLED; kind++) {
        work = from_work_kit_base((from_work_fact_kind)kind);
        from_work_kit_reset(&seen);
        CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_RAISED);
        notice_raise raise;
        memcpy(&raise, seen.bytes, sizeof raise);
        CHECK_EQ_U64(test, raise.choices, 0);
        CHECK_EQ_U64(test, raise.choices_bytes, 0);
        CHECK_EQ_U64(test, raise.can_undo, 0);
        CHECK_EQ_U64(test, seen.out.len, sizeof raise + raise.title_bytes + raise.words_bytes);
    }
}

static void t_table_of_all_facts_with_exact_words(ctest_t *test) {
    check_live_variants(test);
    check_unknown_end_and_priority(test);
    check_agent_variants(test);
    check_item_variants(test);
}

static void check_greek_and_emoji(ctest_t *test) {
    for (size_t offset = 0; offset < GREEK_BYTES; offset += 2) {
        greek_title[offset] = (char)0xCE;
        greek_title[offset + 1] = (char)0xB1;
    }
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    work.title = (core_str_t){greek_title, GREEK_BYTES};
    from_work_kit_reset(&seen);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work, &seen.out), &seen));
    CHECK_EQ_U64(test, seen.texts.title.len, 95);
    CHECK(test, valid_utf8(seen.texts.title));
    CHECK(test, memcmp(seen.texts.title.bytes + 92, "\xe2\x80\xa6", 3) == 0);
    memset(emoji_title, 'c', 92);
    memcpy(emoji_title + 92, "\xf0\x9f\x99\x82", 4);
    memset(emoji_title + 96, 'd', 4);
    work.title = (core_str_t){emoji_title, 100};
    from_work_kit_reset(&seen);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work, &seen.out), &seen));
    CHECK_EQ_U64(test, seen.texts.title.len, 95);
    CHECK(test, valid_utf8(seen.texts.title));
    CHECK(test, memcmp(seen.texts.title.bytes + 92, "\xe2\x80\xa6", 3) == 0);
}

static void t_greek_title_of_200_bytes_is_cut_to_valid_utf8(ctest_t *test) {
    check_greek_and_emoji(test);
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    memset(ascii_exact, 'a', NOTICE_TITLE_MOST);
    work.title = (core_str_t){ascii_exact, NOTICE_TITLE_MOST};
    from_work_kit_reset(&seen);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work, &seen.out), &seen));
    CHECK_EQ_U64(test, seen.texts.title.len, NOTICE_TITLE_MOST);
    CHECK(test, memcmp(seen.texts.title.bytes, ascii_exact, NOTICE_TITLE_MOST) == 0);
    memset(ascii_over, 'b', ASCII_OVER);
    work.title = (core_str_t){ascii_over, ASCII_OVER};
    from_work_kit_reset(&seen);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work, &seen.out), &seen));
    CHECK_EQ_U64(test, seen.texts.title.len, NOTICE_TITLE_MOST);
    CHECK(test, memcmp(seen.texts.title.bytes + 93, "\xe2\x80\xa6", 3) == 0);
}

static void t_titles_with_emoji_are_taken_as_they_are(ctest_t *test) {
    static const char *const titles[] = {
        "I \xe2\x9d\xa4\xef\xb8\x8f the calendar",
        "\xe2\x9a\xa0\xef\xb8\x8f Import is slow",
        "\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb Login page",
    };
    work = from_work_kit_base(FROM_WORK_FACT_PRIORITY_SET);
    for (size_t index = 0; index < sizeof titles / sizeof titles[0]; index++) {
        work.title = core_str_from_cstr(titles[index]);
        work.reason = work.title;
        from_work_kit_reset(&seen);
        CHECK(test, from_work_kit_raised_ok(from_work_raise(&work, &seen.out), &seen));
        CHECK(test, from_work_kit_part_eq(seen.texts.title, titles[index]));
        CHECK(test, from_work_kit_part_has(seen.texts.words, titles[index]));
    }
}

static void check_cut_emoji(ctest_t *test, size_t letters, const char *emoji, const char *want_end) {
    memset(emoji_title, 'c', sizeof emoji_title);
    memcpy(emoji_title + letters, emoji, strlen(emoji));
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    work.title = (core_str_t){emoji_title, sizeof emoji_title};
    from_work_kit_reset(&seen);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work, &seen.out), &seen));
    CHECK_EQ_U64(test, seen.texts.title.len, letters + strlen(want_end));
    CHECK(test, from_work_kit_part_has(seen.texts.title, want_end));
}

static void t_a_cut_leaves_no_hidden_sign_at_the_end(ctest_t *test) {
    check_cut_emoji(test, 86, "\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb", "\xf0\x9f\x91\xa9\xe2\x80\xa6");
    check_cut_emoji(test, 82, "\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb",
                    "\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb\xe2\x80\xa6");
    check_cut_emoji(test, 87, "\xe2\x9d\xa4\xef\xb8\x8f", "\xe2\x9d\xa4\xef\xb8\x8f\xe2\x80\xa6");
}

static void check_words_length_edges(ctest_t *test) {
    work = from_work_kit_base(FROM_WORK_FACT_PRIORITY_SET);
    size_t prefix_len = strlen("Priority set by an agent: from low to high. Reason: .");
    memset(long_reason, 'r', sizeof long_reason);
    work.reason = (core_str_t){long_reason, NOTICE_WORDS_MOST - prefix_len};
    from_work_kit_reset(&seen);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work, &seen.out), &seen));
    CHECK_EQ_U64(test, seen.raise.words_bytes, NOTICE_WORDS_MOST);
    work.reason = (core_str_t){long_reason, NOTICE_WORDS_MOST - prefix_len + 1};
    from_work_kit_reset(&seen);
    CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_TEXT_TOO_LONG);
    CHECK_EQ_U64(test, seen.out.len, 0);
}

static void check_bad_text_result(ctest_t *test, const from_work_fact *fact) {
    from_work_kit_reset(&seen);
    CHECK_EQ_U64(test, from_work_raise(fact, &seen.out), FROM_WORK_BAD_TEXT);
    CHECK_EQ_U64(test, seen.out.len, 0);
}

static void check_non_title_live_texts(ctest_t *test) {
    core_str_t bad = core_str_from_cstr("bad\nline");
    core_str_t empty = {NULL, 0};
    work = from_work_kit_base(FROM_WORK_FACT_LIVE_ONLY_FOR_YOU);
    work.app_name = bad;
    check_bad_text_result(test, &work);
    work.app_name = empty;
    check_bad_text_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_LIVE_ONLY_FOR_YOU);
    work.copy_reason = core_str_from_cstr("shared");
    check_bad_text_result(test, &work);
    work.place_state = FROM_WORK_PLACE_COPY;
    work.copy_reason = bad;
    check_bad_text_result(test, &work);
    work.copy_reason = empty;
    check_bad_text_result(test, &work);
    work.copy_reason = core_str_from_cstr("shared");
    work.app_name = bad;
    check_bad_text_result(test, &work);
    work.place_state = FROM_WORK_PLACE_UNKNOWN;
    work.copy_reason = empty;
    check_bad_text_result(test, &work);
    work.app_name = empty;
    work.copy_reason = core_str_from_cstr("shared");
    check_bad_text_result(test, &work);
}

static void check_non_title_other_texts(ctest_t *test) {
    core_str_t bad = core_str_from_cstr("bad\nline");
    core_str_t empty = {NULL, 0};
    work = from_work_kit_base(FROM_WORK_FACT_PRIORITY_SET);
    work.old_priority = bad;
    check_bad_text_result(test, &work);
    work.old_priority = empty;
    check_bad_text_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_PRIORITY_SET);
    work.new_priority = bad;
    check_bad_text_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_PRIORITY_SET);
    work.reason = bad;
    check_bad_text_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_AGENT_QUESTION);
    work.proposed = bad;
    check_bad_text_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_AGENT_QUESTION);
    work.silence_means = bad;
    check_bad_text_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_FAILED_HANDLED);
    work.what_failed = bad;
    check_bad_text_result(test, &work);
    work.what_failed = empty;
    check_bad_text_result(test, &work);
}

static void t_title_and_text_edges_are_checked(ctest_t *test) {
    static const char *const bad_titles[] = {
        "", "bad\nline", "bad\rline", "bad\tline", "bad\x7f", "\xc3", "\xe2\x80", "a\xe2\x80\xae\x62",
        "a\xe2\x80\x8d\x62", "\xe2\x80\x8d", "a\xef\xb8\x8f", "\xf0\x9f\x91\xa9\xe2\x80\x8d",
    };
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    for (size_t index = 0; index < sizeof bad_titles / sizeof bad_titles[0]; index++) {
        work.title = core_str_from_cstr(bad_titles[index]);
        check_bad_text_result(test, &work);
    }
    memset(bad_tail_title, 'x', sizeof bad_tail_title);
    bad_tail_title[150] = '\n';
    work.title = (core_str_t){bad_tail_title, sizeof bad_tail_title};
    check_bad_text_result(test, &work);
    check_non_title_live_texts(test);
    check_non_title_other_texts(test);
    check_words_length_edges(test);
}

static void check_meta_and_room_refusals(ctest_t *test) {
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    from_work_kit_reset(&seen);
    CHECK_EQ_U64(test, from_work_raise(NULL, &seen.out), FROM_WORK_BAD_ARG);
    CHECK_EQ_U64(test, from_work_raise(&work, NULL), FROM_WORK_BAD_ARG);
    work.source = 0;
    CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_BAD_SOURCE);
    work.source = (uint64_t)INT64_MAX + 1;
    CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_BAD_SOURCE);
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    work.source_system = 0;
    CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_BAD_SOURCE);
    work.source_system = NOTICE_SYSTEM_MOST + 1;
    CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_BAD_SOURCE);
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    uint32_t need = (uint32_t)sizeof(notice_raise) + (uint32_t)work.title.len + 5;
    seen.out.cap = need - 1;
    CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_NO_ROOM);
    CHECK_EQ_U64(test, seen.out.len, 0);
    seen.out.cap = need;
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work, &seen.out), &seen));
}

static void check_fact_edge_refusals(ctest_t *test) {
    work = from_work_kit_base(FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT);
    from_work_kit_reset(&seen);
    work.round = 0;
    CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_BAD_FACT);
    work.round = FROM_WORK_ROUND_MOST + 1;
    CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_BAD_FACT);
    work.round = 1;
    work.remarks_answered = 1;
    CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_BAD_FACT);
    work = from_work_kit_base(FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT);
    work.count = 0;
    CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_BAD_FACT);
    work = from_work_kit_base(FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT);
    work.wait_mode = FROM_WORK_WAIT_FOREVER;
    work.until_s = 0;
    CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_BAD_FACT);
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    work.holds_up_known = false;
    work.holds_up = 2;
    CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_BAD_FACT);
    work = from_work_kit_base(FROM_WORK_FACT_FAILED_HANDLED);
    work.handling = FROM_WORK_HANDLE_UNKNOWN;
    CHECK_EQ_U64(test, from_work_raise(&work, &seen.out), FROM_WORK_BAD_FACT);
}

static void check_bad_fact_result(ctest_t *test, const from_work_fact *fact) {
    from_work_kit_reset(&seen);
    CHECK_EQ_U64(test, from_work_raise(fact, &seen.out), FROM_WORK_BAD_FACT);
    CHECK_EQ_U64(test, seen.out.len, 0);
}

static void check_non_round_and_place_refusals(ctest_t *test) {
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    work.round = 1;
    check_bad_fact_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    work.remarks_answered = 1;
    check_bad_fact_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    work.again = true;
    check_bad_fact_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_READY_FOR_REVIEW);
    work.place_state = FROM_WORK_PLACE_LIVE;
    check_bad_fact_result(test, &work);
    work.place_state = FROM_WORK_PLACE_COPY;
    check_bad_fact_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    work.count = 1;
    check_bad_fact_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_READY_FOR_REVIEW);
    work.count = 2;
    check_bad_fact_result(test, &work);
}

static void check_wait_edge_refusals(ctest_t *test) {
    work = from_work_kit_base(FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT);
    work.until_s = 0;
    check_bad_fact_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_AGENT_QUESTION);
    work.until_s = 0;
    check_bad_fact_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_AGENT_QUESTION);
    work.wait_mode = FROM_WORK_WAIT_FOREVER;
    work.until_s = 0;
    work.wait_seconds = 60;
    check_bad_fact_result(test, &work);
    work.wait_mode = FROM_WORK_WAIT_UNKNOWN;
    check_bad_fact_result(test, &work);
    work.wait_seconds = 0;
    work.until_s = 1900003600;
    check_bad_fact_result(test, &work);
    work = from_work_kit_base(FROM_WORK_FACT_DONE);
    work.wait_seconds = 60;
    check_bad_fact_result(test, &work);
}

static void check_over_refusals(ctest_t *test) {
    uint8_t small[sizeof(notice_over) - 1];
    from_work_over_fact over = {.kind = FROM_WORK_FACT_DONE, .key = {10, 1, 1}, .source = 1, .source_system = 1,
                                .how = NOTICE_HOW_OVER};
    from_work_out out = {.bytes = small, .cap = sizeof small, .len = 99};
    CHECK_EQ_U64(test, from_work_over(&over, &out), FROM_WORK_NO_ROOM);
    CHECK_EQ_U64(test, out.len, 0);
    out = (from_work_out){.bytes = seen.bytes, .cap = sizeof seen.bytes, .len = 99};
    over.how = 4;
    CHECK_EQ_U64(test, from_work_over(&over, &out), FROM_WORK_BAD_FACT);
    over.how = NOTICE_HOW_OVER;
    over.key.seq = 0;
    CHECK_EQ_U64(test, from_work_over(&over, &out), FROM_WORK_BAD_FACT);
    over.key.seq = 10;
    over.kind = (from_work_fact_kind)10;
    CHECK_EQ_U64(test, from_work_over(&over, &out), FROM_WORK_BAD_FACT);
    over.kind = FROM_WORK_FACT_DONE;
    over.source = 0;
    CHECK_EQ_U64(test, from_work_over(&over, &out), FROM_WORK_BAD_SOURCE);
}

static void check_header_and_holds_up(ctest_t *test) {
    work = from_work_kit_base(FROM_WORK_FACT_LIVE_ONLY_FOR_YOU);
    work.holds_up_known = false;
    work.holds_up = 0;
    from_work_kit_reset(&seen);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work, &seen.out), &seen));
    CHECK_EQ_U64(test, seen.raise.source, 9001);
    CHECK_EQ_U64(test, seen.raise.source_system, 3);
    CHECK_EQ_U64(test, seen.raise.opens_number, work.ask.seq);
    CHECK_EQ_U64(test, seen.raise.place, 5);
    CHECK_EQ_U64(test, seen.raise.project, 2);
    CHECK_EQ_U64(test, seen.raise.holds_up, 0);
    CHECK(test, (seen.raise.facts & NOTICE_FACT_HOLDS_UP_NOT_KNOWN) != 0);
    work.holds_up_known = true;
    work.holds_up = 7;
    from_work_kit_reset(&seen);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work, &seen.out), &seen));
    CHECK_EQ_U64(test, seen.raise.holds_up, 7);
    CHECK_EQ_U64(test, seen.raise.facts & NOTICE_FACT_HOLDS_UP_NOT_KNOWN, 0);
}

static void check_item_routing(ctest_t *test, from_work_fact_kind kind) {
    work = from_work_kit_base(kind);
    from_work_kit_reset(&seen);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work, &seen.out), &seen));
    CHECK(test, from_work_kit_subject_eq(seen.raise.subject, work.item));
    CHECK_EQ_U64(test, seen.raise.opens, NOTICE_KINDS_OPEN_ITEM);
    CHECK_EQ_U64(test, seen.raise.opens_number, work.item.seq);
}

static void t_header_and_routing_fields_are_set(ctest_t *test) {
    check_header_and_holds_up(test);
    work = from_work_kit_base(FROM_WORK_FACT_AGENT_QUESTION);
    from_work_kit_reset(&seen);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work, &seen.out), &seen));
    CHECK(test, from_work_kit_subject_eq(seen.raise.subject, work.ask));
    CHECK_EQ_U64(test, seen.raise.opens, NOTICE_KINDS_OPEN_QUESTION);
    CHECK_EQ_U64(test, seen.raise.opens_number, work.ask.seq);
    check_item_routing(test, FROM_WORK_FACT_PRIORITY_SET);
    check_item_routing(test, FROM_WORK_FACT_DONE);
    check_item_routing(test, FROM_WORK_FACT_WENT_LIVE);
    check_item_routing(test, FROM_WORK_FACT_FAILED_HANDLED);
}

static void t_limits_and_refusals_hold(ctest_t *test) {
    check_meta_and_room_refusals(test);
    check_fact_edge_refusals(test);
    check_non_round_and_place_refusals(test);
    check_wait_edge_refusals(test);
    check_over_refusals(test);
}

CTEST_SUITE("from_work_text",
            {"table_of_all_facts_with_exact_words", t_table_of_all_facts_with_exact_words},
            {"greek_title_of_200_bytes_is_cut_to_valid_utf8", t_greek_title_of_200_bytes_is_cut_to_valid_utf8},
            {"no_entry_has_choices_of_its_own", t_no_entry_has_choices_of_its_own},
            {"titles_with_emoji_are_taken_as_they_are", t_titles_with_emoji_are_taken_as_they_are},
            {"a_cut_leaves_no_hidden_sign_at_the_end", t_a_cut_leaves_no_hidden_sign_at_the_end},
            {"title_and_text_edges_are_checked", t_title_and_text_edges_are_checked},
            {"header_and_routing_fields_are_set", t_header_and_routing_fields_are_set},
            {"limits_and_refusals_hold", t_limits_and_refusals_hold})
