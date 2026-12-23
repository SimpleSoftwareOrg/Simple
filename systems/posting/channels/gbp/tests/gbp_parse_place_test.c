#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_parse_bench.h"

enum { PLACE_NOT_READ = 0, PLACE_FOUND = 200, PLACE_ASIDE = 302 };

typedef struct place_row {
    const char *asked;
    const char *body;
    uint8_t outcome;
} place_row;

static const char place_ours[] = "{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}";
static const char place_other_account[] = "{\"name\":\"accounts/100009/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}";
static const char place_other_location[] = "{\"name\":\"accounts/100001/locations/2000021/localPosts/live99\",\"state\":\"LIVE\"}";
static const char place_other_post[] = "{\"name\":\"accounts/100001/locations/200002/localPosts/live9\",\"state\":\"LIVE\"}";
static const char place_refused_elsewhere[] =
    "{\"name\":\"accounts/100001/locations/200003/localPosts/live99\",\"state\":\"REJECTED\"}";
static const char place_full[] = "accounts/100001/locations/200002/localPosts/live99";

static gbp_parsed place_parsed;

static void place_ask(gbp_parse_input *input, const char *number, uint8_t is_moved) {
    static gbp_parse_scratch scratch;
    const gbp_asked asked = {.location = core_str_from_cstr("200002"), .number = core_str_from_cstr(number), .is_moved = is_moved};
    input->asked = &asked;
    gbp_parse_answer(input, &scratch, &place_parsed);
    input->asked = NULL;
}

static void t_gbp_place_a_send_is_ours_only_at_our_location(ctest_t *test) {
    static const place_row rows[] = {{"", place_ours, OUTCALL_OUTCOME_OK},
                                     {"", place_other_account, OUTCALL_OUTCOME_OK},
                                     {"live1", place_ours, OUTCALL_OUTCOME_OK},
                                     {"", place_other_location, OUTCALL_OUTCOME_BAD_ANSWER},
                                     {"", place_refused_elsewhere, OUTCALL_OUTCOME_BAD_ANSWER}};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, PLACE_FOUND, rows[index].body);
        place_ask(&input, rows[index].asked, 0);
        CHECK_EQ_U64(test, place_parsed.result.outcome, rows[index].outcome);
        CHECK_EQ_U64(test, place_parsed.result.exchanged, 1);
        CHECK_EQ_U64(test, gbp_pbench_done_of(&place_parsed.result).remote_id_bytes > 0u, rows[index].outcome == OUTCALL_OUTCOME_OK);
    }
}

static void t_gbp_place_a_change_is_ours_only_with_the_number_asked_for(ctest_t *test) {
    static const place_row rows[] = {{"live99", place_ours, OUTCALL_OUTCOME_OK},
                                     {place_full, place_ours, OUTCALL_OUTCOME_OK},
                                     {"live99", place_other_post, OUTCALL_OUTCOME_BAD_ANSWER},
                                     {place_full, place_other_post, OUTCALL_OUTCOME_BAD_ANSWER},
                                     {"live99", place_other_location, OUTCALL_OUTCOME_BAD_ANSWER},
                                     {"", place_other_post, OUTCALL_OUTCOME_OK}};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_EDIT, PLACE_FOUND, rows[index].body);
        place_ask(&input, rows[index].asked, 0);
        CHECK_EQ_U64(test, place_parsed.result.outcome, rows[index].outcome);
        CHECK_EQ_U64(test, gbp_pbench_done_of(&place_parsed.result).remote_id_bytes > 0u, rows[index].outcome == OUTCALL_OUTCOME_OK);
    }
}

static uint8_t place_look(ctest_t *test, const char *asked, const char *body, uint8_t is_moved) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_CHECK, PLACE_FOUND, body);
    input.by_name = 1u;
    input.is_live = 1u;
    place_ask(&input, asked, is_moved);
    CHECK_EQ_U64(test, place_parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, gbp_pbench_done_of(&place_parsed.result).flags, CHANNELS_DONE_FLAG_EXCHANGED);
    return gbp_pbench_done_of(&place_parsed.result).check_verdict;
}

static void t_gbp_place_a_look_that_answers_for_another_post_is_unsure(ctest_t *test) {
    CHECK_EQ_U64(test, place_look(test, "live99", place_ours, 0), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, place_look(test, "live99", place_other_post, 0), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, gbp_pbench_done_of(&place_parsed.result).remote_id_bytes, 0);
    CHECK_EQ_U64(test, place_look(test, "live99", place_other_location, 0), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, place_look(test, "live99", place_refused_elsewhere, 0), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, place_parsed.message_bytes, 0);
    CHECK_EQ_U64(test, place_look(test, "live99", place_ours, 1), CHANNELS_CHECK_UNSURE);
}

static void t_gbp_place_a_call_sent_aside_is_unclear(ctest_t *test) {
    static const uint16_t operations[] = {CHANNELS_OP_SEND, CHANNELS_OP_EDIT, CHANNELS_OP_DELETE, CHANNELS_OP_CHECK};
    for (size_t index = 0; index < sizeof operations / sizeof operations[0]; index++) {
        gbp_parse_input input = gbp_pbench_input(operations[index], PLACE_ASIDE, place_ours);
        place_ask(&input, "live99", 0);
        CHECK_EQ_U64(test, place_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_U64(test, gbp_pbench_done_of(&place_parsed.result).check_verdict, PLACE_NOT_READ);
        CHECK_EQ_U64(test, gbp_pbench_done_of(&place_parsed.result).remote_id_bytes, 0);
    }
}

CTEST_SUITE("gbp_parse_place",
            {"a_send_is_ours_only_at_our_location", t_gbp_place_a_send_is_ours_only_at_our_location},
            {"a_change_is_ours_only_with_the_number_asked_for", t_gbp_place_a_change_is_ours_only_with_the_number_asked_for},
            {"a_look_that_answers_for_another_post_is_unsure", t_gbp_place_a_look_that_answers_for_another_post_is_unsure},
            {"a_call_sent_aside_is_unclear", t_gbp_place_a_call_sent_aside_is_unclear})
