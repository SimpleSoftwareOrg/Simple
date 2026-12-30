#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/answer_fact/answer_fact.h"

static const uint8_t FACT_POST[EDITORIAL_ID_BYTES] = {1, 2, 3};
static const uint8_t FACT_EVENT[EDITORIAL_ID_BYTES] = {4, 5, 6};

static const call_request FACT_CALL = {.ticket = {.conn = 9, .person = 7, .tool = 3, .caller = 1}, .starts = 2, .args_bytes = 11};

static void t_an_answer_carries_its_call_and_every_number(ctest_t *test) {
    const answer_fact_call asked = {.call = &FACT_CALL, .action = 3};
    const answer_fact_spec spec = {.post_id = FACT_POST, .event_id = FACT_EVENT, .period_from_utc = 10, .period_to_utc = 20, .revision = 4, .count = 5,
                                   .refused_count = 6, .outcome = 1, .audit_outcome = 2, .reason = 8, .has_blob = 1, .tail_bytes = 12};
    const editorial_posting_answered answered = answer_fact_answered(&asked, &spec);
    CHECK_EQ_MEM(test, &answered.call, sizeof answered.call, &FACT_CALL, sizeof FACT_CALL);
    CHECK(test, memcmp(answered.post_id, FACT_POST, sizeof FACT_POST) == 0 && memcmp(answered.event_id, FACT_EVENT, sizeof FACT_EVENT) == 0);
    CHECK_EQ_I64(test, answered.period_from_utc, 10);
    CHECK_EQ_I64(test, answered.period_to_utc, 20);
    CHECK_EQ_U64(test, answered.revision, 4);
    CHECK_EQ_U64(test, answered.count, 5);
    CHECK_EQ_U64(test, answered.refused_count, 6);
    CHECK_EQ_U64(test, answered.tail_bytes, 12);
    CHECK_EQ_U64(test, answered.action, 3);
    CHECK_EQ_U64(test, answered.outcome, 1);
    CHECK_EQ_U64(test, answered.reason, 8);
    CHECK_EQ_U64(test, answered.has_blob, 1);
}

static void t_the_audit_names_the_caller_and_its_own_outcome(ctest_t *test) {
    const answer_fact_call asked = {.call = &FACT_CALL, .action = 3};
    const answer_fact_spec spec = {.post_id = FACT_POST, .outcome = 1, .audit_outcome = 2, .reason = 8};
    const editorial_posting_audited audited = answer_fact_audited(&asked, &spec);
    CHECK_EQ_MEM(test, audited.post_id, sizeof audited.post_id, FACT_POST, sizeof FACT_POST);
    CHECK_EQ_U64(test, audited.call_conn, 9);
    CHECK_EQ_U64(test, audited.person, 7);
    CHECK_EQ_U64(test, audited.action, 3);
    CHECK_EQ_U64(test, audited.caller, 1);
    CHECK_EQ_U64(test, audited.outcome, 2);
    CHECK_EQ_U64(test, audited.reason, 8);
}

static void t_without_a_post_the_ids_stay_empty(ctest_t *test) {
    static const uint8_t none[EDITORIAL_ID_BYTES] = {0};
    const answer_fact_call asked = {.call = &FACT_CALL};
    const answer_fact_spec spec = {.outcome = 1};
    const editorial_posting_answered answered = answer_fact_answered(&asked, &spec);
    const editorial_posting_audited audited = answer_fact_audited(&asked, &spec);
    CHECK(test, memcmp(answered.post_id, none, sizeof none) == 0 && memcmp(answered.event_id, none, sizeof none) == 0);
    CHECK(test, memcmp(audited.post_id, none, sizeof none) == 0);
}

static void t_a_text_the_desk_cannot_type_names_its_first_field(ctest_t *test) {
    const posting_desk_json_result found = {.first_field = "title", .untypeable_count = 3u};
    const posting_desk_json_result many = {.untypeable_count = 70000u};
    answer_fact_spec spec = answer_fact_desk(FACT_POST, &found);
    CHECK(test, spec.post_id == FACT_POST);
    CHECK_EQ_U64(test, spec.outcome, POSTING_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, spec.audit_outcome, POSTING_AUDIT_REFUSED);
    CHECK_EQ_U64(test, spec.reason, POSTING_REASON_DESK_UNTYPEABLE);
    CHECK_EQ_U64(test, spec.count, 3u);
    CHECK_EQ_STR(test, spec.tail, "title");
    CHECK_EQ_U64(test, spec.tail_bytes, 5u);
    spec = answer_fact_desk(FACT_POST, &many);
    CHECK_EQ_U64(test, spec.count, UINT16_MAX);
    CHECK_EQ_U64(test, spec.revision, 70000u);
    CHECK_EQ_STR(test, spec.tail, "unknown");
    CHECK_EQ_U64(test, spec.tail_bytes, 7u);
}

static void t_words_without_room_end_with_a_sentence(ctest_t *test) {
    static const char end[] = "one line\n(cut here: the words have no more room; look at the post with show)\n";
    char room[96];
    posting_view_buf words = {.data = room, .cap = sizeof room};
    answer_fact_spec spec = {0};
    posting_view_buf_cstr(&words, "one line\n");
    answer_fact_take_words(&spec, &words);
    CHECK_EQ_U64(test, spec.tail_bytes, sizeof "one line\n" - 1u);
    posting_view_buf_cstr(&words, "a sentence that is much longer than the room that is left for it, which is why the answer has to be cut");
    answer_fact_take_words(&spec, &words);
    CHECK_EQ_U64(test, spec.tail_bytes, sizeof end - 1u);
    CHECK(test, memcmp(spec.tail, end, sizeof end - 1u) == 0);
}

static void t_an_answer_marked_as_bare_has_no_words(ctest_t *test) {
    char room[8];
    const posting_view_buf words = {.data = room, .cap = sizeof room, .overflow = true};
    answer_fact_spec spec = {.tail_bytes = 1u};
    answer_fact_take_words(&spec, &words);
    CHECK_EQ_U64(test, spec.tail_bytes, 0u);
}

CTEST_SUITE("answer_fact",
            {"a_text_the_desk_cannot_type_names_its_first_field", t_a_text_the_desk_cannot_type_names_its_first_field},
            {"an_answer_carries_its_call_and_every_number", t_an_answer_carries_its_call_and_every_number},
            {"the_audit_names_the_caller_and_its_own_outcome", t_the_audit_names_the_caller_and_its_own_outcome},
            {"without_a_post_the_ids_stay_empty", t_without_a_post_the_ids_stay_empty},
            {"words_without_room_end_with_a_sentence", t_words_without_room_end_with_a_sentence},
            {"an_answer_marked_as_bare_has_no_words", t_an_answer_marked_as_bare_has_no_words})
