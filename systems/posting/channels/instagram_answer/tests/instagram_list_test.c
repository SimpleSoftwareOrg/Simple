#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static instagram_parse_scratch scratch;
static instagram_parse_outcome outcome_buf;
static instagram_parse_outcome outcome_alt;
static instagram_parse_outcome outcome_third;

static const instagram_parse_outcome *parse_list_into(const instagram_check_target *target, const char *body,
                                                      instagram_parse_outcome *dest) {
    instagram_call_record rec = bench_make_record(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    outcall_answered event = bench_make_answered(11, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_parse_input input = {
        .record = &rec,
        .target = target,
        .event = &event,
        .scratch = &scratch,
        .body = core_str_from_cstr(body),
    };
    instagram_parse_answer(&input, dest);
    return dest;
}

static channels_done_arg done_of(const instagram_parse_outcome *outcome) {
    channels_done_arg done;
    memcpy(&done, outcome->result.done_arg, sizeof done);
    return done;
}

static void t_iso_utc_parsing_and_validation(ctest_t *test) {
    int64_t utc1 = 0;
    int64_t utc2 = 0;
    int64_t utc3 = 0;
    CHECK(test, instagram_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00+0000"), &utc1));
    CHECK_EQ_I64(test, utc1, 1769889600);
    CHECK(test, instagram_parse_iso_utc(core_str_from_cstr("2026-01-31T22:00:00+02:00"), &utc2));
    CHECK_EQ_I64(test, utc2, utc1);
    CHECK(test, instagram_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00Z"), &utc3));
    CHECK_EQ_I64(test, utc3, utc1);
    CHECK(test, instagram_parse_iso_utc(core_str_from_cstr("2024-02-29T00:00:00+0000"), &utc1));
    CHECK(test, !instagram_parse_iso_utc(core_str_from_cstr("2026-02-29T00:00:00+0000"), &utc1));
    CHECK(test, !instagram_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00"), &utc1));
    CHECK(test, !instagram_parse_iso_utc(core_str_from_cstr("2026-13-01T00:00:00Z"), &utc1));
}

static void t_list_matches_64_byte_prefix_and_returns_permalink(ctest_t *test) {
    static const char prefix[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    static const char body[] =
        "{\"data\":["
        "{\"id\":\"old_1\",\"caption\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef EXTRA\","
        "\"timestamp\":\"2026-01-31T19:59:59+0000\",\"permalink\":\"https://example.invalid/p/old\"},"
        "{\"id\":\"new_2\",\"caption\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef MORE\","
        "\"timestamp\":\"2026-01-31T20:00:00+0000\",\"permalink\":\"https://example.invalid/p/new\"}"
        "]}";
    instagram_check_target target = bench_make_target(1769889600, prefix, 64);
    const instagram_parse_outcome *out = parse_list_into(&target, body, &outcome_buf);
    channels_done_arg done = done_of(out);
    CHECK_EQ_U64(test, out->result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_MEM(test, done.remote_id, done.remote_id_bytes, "new_2", 5);
    CHECK_EQ_MEM(test, out->permalink, out->permalink_bytes, "https://example.invalid/p/new", 29);
}

static void t_list_clean_without_match_is_absent(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"other_1\",\"caption\":\"Different\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\",\"permalink\":\"https://example.invalid/p/other\"}]}";
    instagram_check_target target = bench_make_target(1769889600, "Wanted", 6);
    const instagram_parse_outcome *out = parse_list_into(&target, body, &outcome_buf);
    CHECK_EQ_U64(test, out->result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done_of(out).check_verdict, CHANNELS_CHECK_ABSENT);
}

static void t_list_two_that_fit_are_unsure_and_name_none(ctest_t *test) {
    static const char row_of_one[] = "{\"id\":\"new_1\",\"caption\":\"Wanted\",\"timestamp\":\"2026-01-31T20:00:00+0000\"}";
    static const char *const seconds[2] = {"new_1", "new_2"};
    static char body[400];
    instagram_check_target target = bench_make_target(1769889600, "Wanted", 6);
    for (uint32_t index = 0; index < 2u; index++) {
        (void)snprintf(body, sizeof body, "{\"data\":[%s,{\"id\":\"%s\",\"caption\":\"Wanted\",\"timestamp\":\"2026-01-31T20:01:00+0000\"}]}",
                       row_of_one, seconds[index]);
        const channels_done_arg done = done_of(parse_list_into(&target, body, &outcome_buf));
        CHECK_EQ_U64(test, done.check_verdict, index == 0 ? CHANNELS_CHECK_PRESENT : CHANNELS_CHECK_UNSURE);
        CHECK_EQ_U64(test, done.remote_id_bytes, index == 0 ? 5u : 0u);
    }
}

static void t_list_empty_data_is_absent(ctest_t *test) {
    instagram_check_target target = bench_make_target(1769889600, "Wanted", 6);
    const instagram_parse_outcome *out = parse_list_into(&target, "{\"data\":[]}", &outcome_buf);
    CHECK_EQ_U64(test, out->result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done_of(out).check_verdict, CHANNELS_CHECK_ABSENT);
}

static void t_list_malformed_item_or_no_target_is_unsure(ctest_t *test) {
    static const char bad_time[] =
        "{\"data\":[{\"id\":\"m_1\",\"caption\":\"Wanted\",\"timestamp\":\"bad\"}]}";
    static const char no_caption[] =
        "{\"data\":[{\"id\":\"m_1\",\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    instagram_check_target target = bench_make_target(1769889600, "Wanted", 6);
    const instagram_parse_outcome *res1 = parse_list_into(&target, bad_time, &outcome_buf);
    const instagram_parse_outcome *res2 = parse_list_into(&target, no_caption, &outcome_alt);
    const instagram_parse_outcome *res3 = parse_list_into(NULL, "{\"data\":[]}", &outcome_third);
    CHECK_EQ_U64(test, done_of(res1).check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, done_of(res2).check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, done_of(res3).check_verdict, CHANNELS_CHECK_UNSURE);
}

static void t_list_bad_shape_is_bad_answer(ctest_t *test) {
    instagram_check_target target = bench_make_target(1769889600, "Wanted", 6);
    CHECK_EQ_U64(test, parse_list_into(&target, "{\"wrong\":[]}", &outcome_buf)->result.outcome,
                 OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parse_list_into(&target, "{\"data\":{}}", &outcome_buf)->result.outcome,
                 OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parse_list_into(&target, "[]", &outcome_buf)->result.outcome,
                 OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_list_short_caption_requires_exact_match(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"m_1\",\"caption\":\"Wanted extra\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    instagram_check_target target = bench_make_target(1769889600, "Wanted", 6);
    const instagram_parse_outcome *out = parse_list_into(&target, body, &outcome_buf);
    CHECK_EQ_U64(test, done_of(out).check_verdict, CHANNELS_CHECK_ABSENT);
}

CTEST_SUITE("instagram_list",
            {"iso_utc_parsing_and_validation", t_iso_utc_parsing_and_validation},
            {"list_matches_64_byte_prefix_and_returns_permalink",
             t_list_matches_64_byte_prefix_and_returns_permalink},
            {"list_clean_without_match_is_absent", t_list_clean_without_match_is_absent},
            {"two_that_fit_are_unsure_and_name_none", t_list_two_that_fit_are_unsure_and_name_none},
            {"list_empty_data_is_absent", t_list_empty_data_is_absent},
            {"list_malformed_item_or_no_target_is_unsure", t_list_malformed_item_or_no_target_is_unsure},
            {"list_bad_shape_is_bad_answer", t_list_bad_shape_is_bad_answer},
            {"list_short_caption_requires_exact_match", t_list_short_caption_requires_exact_match})
