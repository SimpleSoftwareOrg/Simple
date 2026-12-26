#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/askbook/askbook.h"
#include "lib/ds/noticerule/noticerule.h"
#include "systems/notices/foryou/from_work/tests/from_work_kit.h"

enum { BASE_TIME_S = 1900000000, SIXTY_DAYS = 60 };

static from_work_kit_seen seen_first;
static from_work_kit_seen seen_second;
static from_work_fact work_first;
static from_work_fact work_second;
static askbook sim_book;

static void t_mockups_go_to_who_asked_and_to_nobody_else(ctest_t *test) {
    work_first = from_work_kit_base(FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT);
    work_first.person = 77;
    from_work_kit_reset(&seen_first);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_first, &seen_first.out), &seen_first));
    CHECK_EQ_U64(test, seen_first.raise.person, 77);
    CHECK_EQ_U64(test, seen_first.raise.kind, NOTICE_KIND_MOCKUPS_TO_LOOK_AT);
    CHECK(test, from_work_kit_subject_eq(seen_first.raise.subject, work_first.ask));
    work_first.person = 0;
    from_work_kit_reset(&seen_first);
    CHECK_EQ_U64(test, from_work_raise(&work_first, &seen_first.out), FROM_WORK_BAD_FACT);
    CHECK_EQ_U64(test, seen_first.out.len, 0);
    work_second = from_work_kit_base(FROM_WORK_FACT_FAILED_HANDLED);
    work_second.person = 0;
    from_work_kit_reset(&seen_first);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_second, &seen_first.out), &seen_first));
    CHECK_EQ_U64(test, seen_first.raise.person, 0);
    work_second.person = 77;
    from_work_kit_reset(&seen_first);
    CHECK_EQ_U64(test, from_work_raise(&work_second, &seen_first.out), FROM_WORK_BAD_FACT);
}

static void check_round_pair(ctest_t *test, from_work_fact_kind kind, const char *want_words) {
    work_first = from_work_kit_base(kind);
    work_first.ask = (from_work_key){.seq = 601, .cluster = 2, .epoch = 1};
    from_work_kit_reset(&seen_first);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_first, &seen_first.out), &seen_first));
    CHECK(test, from_work_kit_subject_eq(seen_first.raise.subject, work_first.ask));
    from_work_over_fact close_one = {.kind = kind, .key = work_first.ask, .source = 9002, .person = 42,
                                     .source_system = 3, .how = NOTICE_HOW_ANSWERED};
    CHECK(test, from_work_kit_over_ok(&close_one, seen_first.raise.kind));
    work_second = work_first;
    work_second.ask = (from_work_key){.seq = 602, .cluster = 2, .epoch = 1};
    work_second.round = 2;
    work_second.remarks_answered = 3;
    work_second.source = 9003;
    from_work_kit_reset(&seen_second);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_second, &seen_second.out), &seen_second));
    CHECK(test, from_work_kit_subject_eq(seen_second.raise.subject, work_second.ask));
    CHECK(test, memcmp(seen_first.raise.subject, seen_second.raise.subject, NOTICE_SUBJECT_BYTES) != 0);
    CHECK(test, from_work_kit_part_eq(seen_second.texts.words, want_words));
}

static void check_round_one_again(ctest_t *test, from_work_fact_kind kind, const char *want_words) {
    work_first = from_work_kit_base(kind);
    work_first.round = 1;
    work_first.again = true;
    work_first.remarks_answered = 3;
    from_work_kit_reset(&seen_first);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_first, &seen_first.out), &seen_first));
    CHECK(test, from_work_kit_part_eq(seen_first.texts.words, want_words));
}

static void t_a_second_round_makes_a_new_entry_and_the_first_leaves(ctest_t *test) {
    check_round_pair(test, FROM_WORK_FACT_READY_FOR_REVIEW,
                     "Round 2: 3 remarks answered. Ready for review. It waits until you answer.");
    check_round_pair(test, FROM_WORK_FACT_EXAMPLES_TO_CONFIRM,
                     "Round 2: 3 remarks answered. Examples to confirm: 3. "
                     "After the wait the work goes on and the examples stay marked \"not confirmed\".");
    check_round_pair(test, FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT,
                     "Round 2: 3 remarks answered. Mockups to look at: 3 variants. "
                     "After the wait the first variant is built and marked \"nobody has looked\".");
    check_round_one_again(test, FROM_WORK_FACT_READY_FOR_REVIEW,
                          "Round 1: 3 remarks answered. Ready for review. It waits until you answer.");
    check_round_one_again(test, FROM_WORK_FACT_EXAMPLES_TO_CONFIRM,
                          "Round 1: 3 remarks answered. Examples to confirm: 3. "
                          "After the wait the work goes on and the examples stay marked \"not confirmed\".");
    check_round_one_again(test, FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT,
                          "Round 1: 3 remarks answered. Mockups to look at: 3 variants. "
                          "After the wait the first variant is built and marked \"nobody has looked\".");
    work_first = from_work_kit_base(FROM_WORK_FACT_READY_FOR_REVIEW);
    work_first.round = 4;
    work_first.remarks_answered = 1;
    from_work_kit_reset(&seen_first);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_first, &seen_first.out), &seen_first));
    CHECK(test, from_work_kit_part_eq(seen_first.texts.words,
                                      "Round 4: 1 remark answered. Ready for review. It waits until you answer."));
}

static void check_never_says_it_was_on(ctest_t *test, const ev_bytes *words) {
    CHECK(test, !from_work_kit_part_has_ci(*words, "switches it off"));
    CHECK(test, !from_work_kit_part_has_ci(*words, "leaves it on"));
}

static void check_copy_words(ctest_t *test, const ev_bytes *words) {
    CHECK(test, !from_work_kit_part_has_ci(*words, "live"));
    CHECK(test, from_work_kit_part_has(*words, "This cannot be on for you alone."));
    CHECK(test, from_work_kit_part_has(*words, "shared total"));
    CHECK(test, from_work_kit_part_has_ci(*words, "you see it on a copy of the data; what you do there is not real"));
    CHECK(test, from_work_kit_part_has(*words, "starts with a part of the users"));
    check_never_says_it_was_on(test, words);
}

static void t_a_copy_is_never_called_live(ctest_t *test) {
    work_first = from_work_kit_base(FROM_WORK_FACT_LIVE_ONLY_FOR_YOU);
    work_first.place_state = FROM_WORK_PLACE_COPY;
    work_first.copy_reason = core_str_from_cstr("shared total");
    work_first.app_name = (core_str_t){NULL, 0};
    from_work_kit_reset(&seen_first);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_first, &seen_first.out), &seen_first));
    CHECK_EQ_U64(test, seen_first.raise.state, NOTICE_STATE_COPY);
    CHECK_EQ_U64(test, seen_first.raise.opens, NOTICE_KINDS_OPEN_APPLICATION);
    CHECK(test, !from_work_kit_part_has_ci(seen_first.texts.title, "live"));
    CHECK(test, from_work_kit_part_has(seen_first.texts.words, "Ready to try on a copy."));
    check_copy_words(test, &seen_first.texts.words);
    work_first.round = 2;
    work_first.remarks_answered = 3;
    from_work_kit_reset(&seen_second);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_first, &seen_second.out), &seen_second));
    CHECK(test, from_work_kit_part_has(seen_second.texts.words, "Ready to try on a copy again: 3 remarks answered."));
    check_copy_words(test, &seen_second.texts.words);
}

static void check_says_neither(ctest_t *test, const ev_bytes *part) {
    CHECK(test, !from_work_kit_part_has_ci(*part, "live"));
    CHECK(test, !from_work_kit_part_has_ci(*part, "copy"));
}

static void t_not_known_says_neither(ctest_t *test) {
    work_first = from_work_kit_base(FROM_WORK_FACT_LIVE_ONLY_FOR_YOU);
    work_first.place_state = FROM_WORK_PLACE_UNKNOWN;
    work_first.app_name = (core_str_t){NULL, 0};
    from_work_kit_reset(&seen_first);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_first, &seen_first.out), &seen_first));
    CHECK_EQ_U64(test, seen_first.raise.state, NOTICE_STATE_NOT_KNOWN);
    CHECK_EQ_U64(test, seen_first.raise.opens, NOTICE_KINDS_OPEN_QUESTION);
    check_says_neither(test, &seen_first.texts.title);
    check_says_neither(test, &seen_first.texts.words);
    check_never_says_it_was_on(test, &seen_first.texts.words);
    CHECK(test, from_work_kit_part_has(seen_first.texts.words, "Ready for your last look."));
    work_first.round = 2;
    work_first.remarks_answered = 2;
    from_work_kit_reset(&seen_second);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_first, &seen_second.out), &seen_second));
    check_says_neither(test, &seen_second.texts.words);
    check_never_says_it_was_on(test, &seen_second.texts.words);
    CHECK(test, from_work_kit_part_has(seen_second.texts.words, "Ready for your last look again: 2 remarks answered."));
}

static void check_live_again_single_flag(ctest_t *test, uint32_t round, bool again, const char *want_prefix) {
    work_second = from_work_kit_base(FROM_WORK_FACT_LIVE_ONLY_FOR_YOU);
    work_second.ask = (from_work_key){.seq = 703, .cluster = 1, .epoch = 1};
    work_second.round = round;
    work_second.again = again;
    work_second.remarks_answered = again ? 3 : 2;
    from_work_kit_reset(&seen_second);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_second, &seen_second.out), &seen_second));
    CHECK(test, from_work_kit_part_has(seen_second.texts.words, want_prefix));
}

static void t_sent_back_and_live_again_has_a_new_cause_and_says_again(ctest_t *test) {
    work_first = from_work_kit_base(FROM_WORK_FACT_LIVE_ONLY_FOR_YOU);
    work_first.ask = (from_work_key){.seq = 701, .cluster = 1, .epoch = 1};
    from_work_kit_reset(&seen_first);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_first, &seen_first.out), &seen_first));
    CHECK(test, from_work_kit_part_eq(seen_first.texts.title, "Export calendar"));
    CHECK(test, !from_work_kit_part_has_ci(seen_first.texts.title, "live"));
    from_work_over_fact back = {.kind = FROM_WORK_FACT_LIVE_ONLY_FOR_YOU, .key = work_first.ask, .source = 9002,
                                .person = 42, .source_system = 3, .how = NOTICE_HOW_ANSWERED};
    CHECK(test, from_work_kit_over_ok(&back, NOTICE_KIND_LIVE_ONLY_FOR_YOU));
    work_second = work_first;
    work_second.ask = (from_work_key){.seq = 702, .cluster = 1, .epoch = 1};
    work_second.round = 2;
    work_second.again = true;
    work_second.remarks_answered = 3;
    work_second.source = 9003;
    from_work_kit_reset(&seen_second);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_second, &seen_second.out), &seen_second));
    CHECK(test, memcmp(seen_first.raise.subject, seen_second.raise.subject, NOTICE_SUBJECT_BYTES) != 0);
    CHECK(test, from_work_kit_subject_eq(seen_second.raise.subject, work_second.ask));
    CHECK(test, from_work_kit_part_eq(seen_second.texts.title, "Export calendar"));
    CHECK(test, from_work_kit_part_has(seen_second.texts.words, "Live for you again: 3 remarks answered."));
    check_live_again_single_flag(test, 1, true, "Live for you again: 3 remarks answered.");
    check_live_again_single_flag(test, 2, false, "Live for you again: 2 remarks answered.");
}

static void t_a_decided_item_leaves_the_list(ctest_t *test) {
    static const uint16_t want_kinds[] = {
        NOTICE_KIND_LIVE_ONLY_FOR_YOU, NOTICE_KIND_READY_FOR_REVIEW, NOTICE_KIND_EXAMPLES_TO_CONFIRM,
        NOTICE_KIND_MOCKUPS_TO_LOOK_AT, NOTICE_KIND_PRIORITY_SET, NOTICE_KIND_AGENT_QUESTION,
        NOTICE_KIND_DONE, NOTICE_KIND_WENT_LIVE, NOTICE_KIND_FAILED_HANDLED,
    };
    for (uint32_t index = 0; index < 9; index++) {
        from_work_fact_kind kind = (from_work_fact_kind)(index + 1);
        from_work_over_fact over = {
            .kind = kind,
            .key = {.seq = 800 + index, .cluster = 5, .epoch = 9},
            .source = 9100 + index,
            .person = kind == FROM_WORK_FACT_FAILED_HANDLED ? 0 : 42,
            .source_system = 4,
            .how = (uint8_t)((index % 3) + 1),
        };
        CHECK(test, from_work_kit_over_ok(&over, want_kinds[index]));
    }
}

static void add_ask_to_book(ctest_t *test, uint64_t seq, askbook_kind kind, uint32_t minutes) {
    askbook_fact fact;
    memset(&fact, 0, sizeof fact);
    fact.kind = ASKBOOK_ASKED;
    fact.time_s = BASE_TIME_S;
    fact.question.ask = (askbook_key){.seq = seq, .cluster = 1, .epoch = 1};
    fact.question.item = (askbook_key){.seq = 100, .cluster = 1, .epoch = 1};
    fact.question.asker = 7;
    fact.question.kind = kind;
    fact.question.person = 42;
    fact.question.project = 2;
    fact.question.undo = ASKBOOK_CAN_BE_UNDONE;
    fact.question.minutes = minutes;
    if (kind == ASKBOOK_LIVE_ONLY_FOR_YOU || kind == ASKBOOK_APPROVE) {
        fact.question.paper.hash[0] = 1;
        fact.question.paper.length = 10;
    }
    if (kind == ASKBOOK_LIVE_ONLY_FOR_YOU) {
        fact.question.place = ASKBOOK_LIVE;
        fact.question.reach = ASKBOOK_ONE_PERSON;
    }
    CHECK_EQ_U64(test, askbook_apply(&sim_book, &fact), ASKBOOK_APPLIED);
}

static noticerule_entry entry_of(const notice_raise *raise) {
    return (noticerule_entry){
        .until = raise->until_s,
        .facts = raise->facts & 7U,
        .choices = raise->choices,
        .proposal = raise->proposal,
        .can_undo = raise->can_undo != 0,
    };
}

static void check_never_ends(ctest_t *test, from_work_fact_kind kind) {
    work_first = from_work_kit_base(kind);
    from_work_kit_reset(&seen_first);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_first, &seen_first.out), &seen_first));
    CHECK_EQ_U64(test, seen_first.raise.until_s, 0);
    CHECK_EQ_U64(test, seen_first.raise.facts & NOTICE_FACT_UNTIL_NOT_KNOWN, 0);
    noticerule_entry entry = entry_of(&seen_first.raise);
    for (uint32_t day = 0; day <= SIXTY_DAYS; day++) {
        uint64_t now_s = (uint64_t)BASE_TIME_S + (uint64_t)day * FROM_WORK_DAY_S;
        CHECK_EQ_U64(test, noticerule_silence(&entry, now_s), NOTICERULE_STAY);
    }
    work_first.wait_mode = FROM_WORK_WAIT_UNTIL;
    work_first.until_s = BASE_TIME_S + FROM_WORK_DAY_S;
    from_work_kit_reset(&seen_first);
    CHECK_EQ_U64(test, from_work_raise(&work_first, &seen_first.out), FROM_WORK_BAD_FACT);
}

static void check_ends_after_day(ctest_t *test, from_work_fact_kind kind, askbook_kind book_kind, uint64_t seq) {
    work_first = from_work_kit_base(kind);
    work_first.until_s = BASE_TIME_S + FROM_WORK_DAY_S;
    from_work_kit_reset(&seen_first);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work_first, &seen_first.out), &seen_first));
    CHECK_EQ_U64(test, seen_first.raise.until_s, work_first.until_s);
    noticerule_entry entry = entry_of(&seen_first.raise);
    CHECK_EQ_U64(test, noticerule_silence(&entry, work_first.until_s - 1), NOTICERULE_WAIT);
    add_ask_to_book(test, seq, book_kind, FROM_WORK_DAY_S / FROM_WORK_MINUTE_S);
    CHECK(test, askbook_due(&sim_book, work_first.until_s - 1) == NULL);
    const askbook_ask *due = askbook_due(&sim_book, work_first.until_s);
    CHECK(test, due != NULL && due->question.ask.seq == seq);
}

static void t_a_review_and_a_live_change_never_go_on_without_an_answer(ctest_t *test) {
    memset(&sim_book, 0, sizeof sim_book);
    check_never_ends(test, FROM_WORK_FACT_LIVE_ONLY_FOR_YOU);
    check_never_ends(test, FROM_WORK_FACT_READY_FOR_REVIEW);
    add_ask_to_book(test, 1, ASKBOOK_LIVE_ONLY_FOR_YOU, 0);
    add_ask_to_book(test, 2, ASKBOOK_APPROVE, 0);
    for (uint32_t day = 0; day <= SIXTY_DAYS; day++) {
        uint64_t now_s = (uint64_t)BASE_TIME_S + (uint64_t)day * FROM_WORK_DAY_S;
        CHECK(test, askbook_due(&sim_book, now_s) == NULL);
    }
    check_ends_after_day(test, FROM_WORK_FACT_EXAMPLES_TO_CONFIRM, ASKBOOK_CONFIRM_EXAMPLES, 3);
    memset(&sim_book, 0, sizeof sim_book);
    check_ends_after_day(test, FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT, ASKBOOK_LOOK_AT_MOCKUPS, 4);
}

static void spoil_unused_texts(from_work_fact *fact) {
    core_str_t bad = core_str_from_cstr("bad\nline");
    if (fact->kind != FROM_WORK_FACT_LIVE_ONLY_FOR_YOU) fact->app_name = fact->copy_reason = bad;
    if (fact->kind != FROM_WORK_FACT_PRIORITY_SET) fact->old_priority = fact->new_priority = fact->reason = bad;
    if (fact->kind != FROM_WORK_FACT_AGENT_QUESTION) fact->proposed = fact->silence_means = bad;
    if (fact->kind != FROM_WORK_FACT_FAILED_HANDLED) fact->what_failed = bad;
}

static void t_texts_a_kind_does_not_use_are_not_read(ctest_t *test) {
    for (int kind = FROM_WORK_FACT_LIVE_ONLY_FOR_YOU; kind <= FROM_WORK_FACT_FAILED_HANDLED; kind++) {
        work_first = from_work_kit_base((from_work_fact_kind)kind);
        from_work_kit_reset(&seen_first);
        CHECK_EQ_U64(test, from_work_raise(&work_first, &seen_first.out), FROM_WORK_RAISED);
        spoil_unused_texts(&work_first);
        from_work_kit_reset(&seen_second);
        CHECK_EQ_U64(test, from_work_raise(&work_first, &seen_second.out), FROM_WORK_RAISED);
        CHECK(test, memcmp(seen_first.bytes, seen_second.bytes, sizeof seen_first.bytes) == 0);
    }
}

CTEST_SUITE("from_work",
            {"texts_a_kind_does_not_use_are_not_read", t_texts_a_kind_does_not_use_are_not_read},
            {"mockups_go_to_who_asked_and_to_nobody_else", t_mockups_go_to_who_asked_and_to_nobody_else},
            {"a_second_round_makes_a_new_entry_and_the_first_leaves", t_a_second_round_makes_a_new_entry_and_the_first_leaves},
            {"a_copy_is_never_called_live", t_a_copy_is_never_called_live},
            {"not_known_says_neither", t_not_known_says_neither},
            {"sent_back_and_live_again_has_a_new_cause_and_says_again", t_sent_back_and_live_again_has_a_new_cause_and_says_again},
            {"a_decided_item_leaves_the_list", t_a_decided_item_leaves_the_list},
            {"a_review_and_a_live_change_never_go_on_without_an_answer", t_a_review_and_a_live_change_never_go_on_without_an_answer})
