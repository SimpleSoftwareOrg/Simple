#include <string.h>

#include "ctest/ctest.h"
#include "tools/postshadow/tests/postshadow_test_kit.h"

static postshadow_kit_lines wcli_out;
static postshadow_kit_lines wcli_err;
static unsigned char wcli_exp_bytes[4096];

static postshadow_status postshadow_wcli_run(const char *export_text, const postshadow_options *opts) {
    postshadow_run_args args;
    size_t length = strlen(export_text);
    postshadow_kit_lines_clear(&wcli_out);
    postshadow_kit_lines_clear(&wcli_err);
    if (length > 0) memcpy(wcli_exp_bytes, export_text, length);
    args = (postshadow_run_args){
        .log_source = postshadow_kit_log_source(),
        .export_data = wcli_exp_bytes,
        .export_size = length,
        .options = opts,
        .out_sink = postshadow_kit_lines_sink(&wcli_out),
        .err_sink = postshadow_kit_lines_sink(&wcli_err),
    };
    return postshadow_run_memory(&args, postshadow_kit_work());
}

static void postshadow_wcli_seed_log(ctest_t *test) {
    posting_zone_setting zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    postshadow_kit_weekly weekly = {
        .event_tag = 1u,
        .channel = 10u,
        .lang = {'e', 'n'},
        .text = "Amber Beats week round-up",
        .images = {"poster-week"},
        .image_count = 1u,
        .schedule = true,
        .due_utc = 1800007200,
    };
    CHECK(test, postshadow_kit_open());
    CHECK(test, postshadow_kit_set_zone(&zone));
    CHECK(test, postshadow_kit_add_weekly_draft(&weekly));
    CHECK(test, postshadow_kit_finish_log());
}

static void postshadow_wcli_match_and_diffs(ctest_t *test) {
    postshadow_options opts;
    const char *exact = "telegram\t-\t2027-01-15T10:00:00Z\ten\tAmber Beats week round-up\tposter-week\n";
    const char *one_letter = "telegram\t-\t2027-01-15T10:00:00Z\ten\tAmber Beats week round-uX\tposter-week\n";
    const char *two_hours = "telegram\t-\t2027-01-15T12:00:00Z\ten\tAmber Beats week round-up\tposter-week\n";
    const char *other_pic = "telegram\t-\t2027-01-15T10:00:00Z\ten\tAmber Beats week round-up\tposter-other\n";
    const char *reminder =
        "look at the phone: the picture, the links and the order of the nights are not compared by this tool";
    postshadow_default_options(&opts);
    CHECK(test, postshadow_parse_channel_map_arg("10=1", &opts.channel_map,
                                                 postshadow_kit_lines_sink(&wcli_err)));
    postshadow_wcli_seed_log(test);
    CHECK_EQ_I64(test, postshadow_wcli_run(exact, &opts), POSTSHADOW_OK);
    CHECK(test, postshadow_kit_lines_contain(&wcli_out, "channel_10->telegram"));
    CHECK(test, postshadow_kit_lines_contain(&wcli_out, reminder));
    CHECK_EQ_I64(test, postshadow_wcli_run(one_letter, &opts), POSTSHADOW_DIFF);
    CHECK(test, postshadow_kit_lines_contain(&wcli_out, "- channel_10->telegram en text_differs"));
    CHECK_EQ_I64(test, postshadow_wcli_run(two_hours, &opts), POSTSHADOW_DIFF);
    CHECK(test, postshadow_kit_lines_contain(&wcli_out, "- channel_10->telegram en time_differs"));
    CHECK_EQ_I64(test, postshadow_wcli_run(other_pic, &opts), POSTSHADOW_DIFF);
    CHECK(test, postshadow_kit_lines_contain(&wcli_out, "- channel_10->telegram en images_differ"));
}

static void postshadow_wcli_no_record_and_inputs_unchanged(ctest_t *test) {
    postshadow_options opts;
    const char *exact = "telegram\t-\t2027-01-15T10:00:00Z\ten\tAmber Beats week round-up\tposter-week\n";
    const char *event_only = "viber\t20000000000000000000000000000009\t2027-01-15T10:00:00Z\ten\tOther\t\n";
    size_t log_len_before = 0;
    size_t log_len_after = 0;
    uint32_t log_crc_before;
    uint32_t exp_crc_before;
    postshadow_default_options(&opts);
    CHECK(test, postshadow_parse_channel_map_arg("10=1", &opts.channel_map,
                                                 postshadow_kit_lines_sink(&wcli_err)));
    postshadow_wcli_seed_log(test);
    log_crc_before = postshadow_kit_fs_crc(&log_len_before);
    exp_crc_before = rawfile_crc32c((const unsigned char *)exact, strlen(exact));
    CHECK_EQ_I64(test, postshadow_wcli_run(exact, &opts), POSTSHADOW_OK);
    CHECK_EQ_U64(test, postshadow_kit_fs_crc(&log_len_after), log_crc_before);
    CHECK_EQ_U64(test, log_len_after, log_len_before);
    CHECK_EQ_U64(test, rawfile_crc32c(wcli_exp_bytes, strlen(exact)), exp_crc_before);
    CHECK_EQ_I64(test, postshadow_wcli_run("", &opts), POSTSHADOW_NOTHING);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.left_here, 1u);
    CHECK_EQ_I64(test, postshadow_wcli_run(event_only, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.extra, 1u);
    CHECK(test, postshadow_kit_lines_contain(&wcli_out, "- channel_10->telegram en extra"));
}

static void postshadow_wcli_one_week(ctest_t *test, const char *monday, postshadow_options *opts) {
    postshadow_default_options(opts);
    CHECK(test, postshadow_parse_week_arg(monday, &opts->filter_week_day, postshadow_kit_lines_sink(&wcli_err)));
    opts->has_filter_week = true;
}

static void postshadow_wcli_event_posted_the_week_before(ctest_t *test) {
    postshadow_options opts;
    postshadow_kit_draft draft = {.event_tag = 1u, .channel = 1u, .lang = {'e', 'n'}, .event_start_utc = 1800439200,
                                  .text = "Night show", .schedule = true, .due_utc = 1800007200};
    const char *posted = "telegram\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\ten\tNight show\t\n";
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_draft(&draft));
    CHECK(test, postshadow_kit_finish_log());
    postshadow_wcli_one_week(test, "2027-01-11", &opts);
    CHECK_EQ_I64(test, postshadow_wcli_run(posted, &opts), POSTSHADOW_OK);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.match, 1u);
    CHECK_EQ_I64(test, postshadow_wcli_run("", &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.extra, 1u);
    postshadow_wcli_one_week(test, "2027-01-18", &opts);
    CHECK_EQ_I64(test, postshadow_wcli_run(posted, &opts), POSTSHADOW_NOTHING);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.outside_week, 1u);
}

static void postshadow_wcli_not_planned_is_no_match(ctest_t *test) {
    postshadow_options opts;
    const char *posted = "telegram\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\ten\tNight show\t\n";
    postshadow_default_options(&opts);
    for (uint32_t round = 0u; round < 3u; round++) {
        const postshadow_kit_draft draft = {.event_tag = 1u, .channel = 1u, .lang = {'e', 'n'}, .event_start_utc = 1800439200,
                                            .text = "Night show", .approve = round == 1u, .schedule = round == 2u, .due_utc = 1800007200};
        CHECK(test, postshadow_kit_open_in_zone());
        CHECK(test, postshadow_kit_add_draft(&draft));
        CHECK(test, postshadow_kit_finish_log());
        CHECK_EQ_I64(test, postshadow_wcli_run(posted, &opts), round == 2u ? POSTSHADOW_OK : POSTSHADOW_DIFF);
        CHECK_EQ_U64(test, postshadow_kit_work()->report.total.not_planned, round == 2u ? 0u : 1u);
        CHECK(test, postshadow_kit_lines_contain(&wcli_out, "telegram en not_planned") == (round != 2u));
    }
}

static void postshadow_wcli_nothing_compared_is_no_success(ctest_t *test) {
    static const char OTHER_WEEK[] = "telegram\t-\t2027-01-22T10:00:00Z\ten\tOther week\t\n";
    postshadow_options opts;
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_finish_log());
    postshadow_wcli_one_week(test, "2027-01-11", &opts);
    CHECK_EQ_I64(test, postshadow_wcli_run("", &opts), POSTSHADOW_NOTHING);
    CHECK(test, postshadow_kit_lines_contain(&wcli_out, "nothing was compared"));
    CHECK_EQ_I64(test, postshadow_wcli_run(OTHER_WEEK, &opts), POSTSHADOW_NOTHING);
    CHECK(test, postshadow_kit_lines_contain(&wcli_out, "1 published records lie outside the asked week"));
}

static void postshadow_wcli_planned_twice_is_told(ctest_t *test) {
    static const char SAID[] = "1 posts are planned here on a channel that --as replaces";
    postshadow_options opts;
    postshadow_kit_draft draft = {.event_tag = 1u, .channel = 10u, .lang = {'e', 'n'}, .event_start_utc = 1800439200,
                                  .text = "Night show", .schedule = true, .due_utc = 1800007200};
    const char *posted = "telegram\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\ten\tNight show\t\n";
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_draft(&draft));
    draft.channel = 1u;
    CHECK(test, postshadow_kit_add_draft(&draft));
    CHECK(test, postshadow_kit_finish_log());
    postshadow_wcli_one_week(test, "2027-01-11", &opts);
    CHECK(test, postshadow_parse_channel_map_arg("10=1", &opts.channel_map, postshadow_kit_lines_sink(&wcli_err)));
    CHECK_EQ_I64(test, postshadow_wcli_run(posted, &opts), POSTSHADOW_LEFT_OVER);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.match, 1u);
    CHECK(test, postshadow_kit_lines_contain(&wcli_out, SAID));
}

static void postshadow_wcli_sent_but_closed_here_is_left_over(ctest_t *test) {
    static const char OF_EVENT[] = "telegram\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\ten\tNight show\t\n";
    static const char OTHER_WORDS[] = "telegram\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\ten\tOther words\t\n";
    static const char AND_ANOTHER[] = "telegram\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\ten\tNight show\t\n"
                                      "telegram\t20000000000000000000000000000009\t2027-01-15T10:00:00Z\ten\tUnknown\t\n";
    static const postshadow_status EVENT_STATUS[2] = {POSTSHADOW_DIFF, POSTSHADOW_LEFT_OVER};
    static const char *const SHORT_LINE[2] = {"telegram en missing,held_here held_post=1000000000000000",
                                               "telegram en missing,closed_here closed_post=1000000000000000"};
    static const char *const LONG_LINE[2] = {"telegram en missing,held_here held_post=100000000000000000000000",
                                              "telegram en missing,closed_here closed_post=100000000000000000000000"};
    postshadow_options opts;
    for (uint32_t round = 0u; round < 2u; round++) {
        const postshadow_kit_draft draft = {.event_tag = 1u, .channel = 1u, .lang = {'e', 'n'}, .event_start_utc = 1800439200,
                                            .text = "Night show", .mark_stale = round == 0u, .withdraw = round == 1u};
        CHECK(test, postshadow_kit_open_in_zone());
        CHECK(test, postshadow_kit_add_draft(&draft));
        CHECK(test, postshadow_kit_finish_log());
        postshadow_wcli_one_week(test, "2027-01-11", &opts);
        CHECK_EQ_I64(test, postshadow_wcli_run(OTHER_WORDS, &opts), POSTSHADOW_DIFF);
        CHECK(test, postshadow_kit_lines_contain(&wcli_out, SHORT_LINE[round]));
        CHECK_EQ_I64(test, postshadow_wcli_run(OF_EVENT, &opts), EVENT_STATUS[round]);
        CHECK(test, postshadow_kit_lines_contain(&wcli_out, LONG_LINE[round]));
        CHECK(test, postshadow_kit_lines_contain(&wcli_out, "1 published records are of posts that a person closed here") == (round == 1u));
        CHECK_EQ_I64(test, postshadow_wcli_run(AND_ANOTHER, &opts), POSTSHADOW_DIFF);
    }
}

static void postshadow_wcli_an_hour_is_told_in_minutes(ctest_t *test) {
    static const char COMPARED[] = "compared: 1 pairs, planned in Simple (1 posts) with sent by the other publisher (1 records); "
                                   "what Simple itself sent or held back is not looked at";
    const char *late = "telegram\t-\t2027-01-15T11:00:00Z\ten\tAmber Beats week round-up\tposter-week\n";
    const char *soon = "telegram\t-\t2027-01-15T10:03:01Z\ten\tAmber Beats week round-up\tposter-week\n";
    postshadow_options opts;
    postshadow_wcli_seed_log(test);
    postshadow_wcli_one_week(test, "2027-01-11", &opts);
    CHECK(test, postshadow_parse_channel_map_arg("10=1", &opts.channel_map, postshadow_kit_lines_sink(&wcli_err)));
    CHECK_EQ_I64(test, postshadow_wcli_run(late, &opts), POSTSHADOW_DIFF);
    CHECK(test, postshadow_kit_lines_contain(&wcli_out, "en time_differs sent_later_min=60 day=2027-01-15"));
    CHECK_EQ_I64(test, postshadow_wcli_run(soon, &opts), POSTSHADOW_OK);
    CHECK(test, postshadow_kit_lines_contain(&wcli_out, "4 min is the largest difference of time among the matches"));
    CHECK_EQ_MEM(test, wcli_out.data + wcli_out.offsets[wcli_out.count - 1u], wcli_out.lengths[wcli_out.count - 1u], COMPARED, sizeof COMPARED - 1u);
}

static void postshadow_wcli_week_where_the_other_was_silent(ctest_t *test) {
    postshadow_options opts;
    postshadow_wcli_seed_log(test);
    postshadow_wcli_one_week(test, "2027-01-11", &opts);
    CHECK_EQ_I64(test, postshadow_wcli_run("", &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.extra, 1u);
    CHECK(test, postshadow_kit_lines_contain(&wcli_out, "- channel_10 en extra day=2027-01-15"));
    CHECK(test, !postshadow_kit_lines_contain(&wcli_err, "time zone"));
    postshadow_wcli_one_week(test, "2027-01-18", &opts);
    CHECK_EQ_I64(test, postshadow_wcli_run("", &opts), POSTSHADOW_NOTHING);
}

static void postshadow_wcli_no_zone_is_an_error(ctest_t *test) {
    postshadow_options opts;
    postshadow_kit_weekly weekly = {.event_tag = 1u, .channel = 1u, .lang = {'e', 'n'}, .text = "Round-up",
                                    .schedule = true, .due_utc = 1800007200};
    const char *posted = "telegram\t-\t2027-01-15T10:00:00Z\ten\tRound-up\t\n";
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open());
    CHECK(test, postshadow_kit_add_weekly_draft(&weekly));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_wcli_run(posted, &opts), POSTSHADOW_ERR_NO_ZONE);
    CHECK_EQ_U64(test, wcli_out.count, 0u);
    CHECK(test, postshadow_kit_lines_contain(&wcli_err, "no time zone of the venue"));
}

static void postshadow_wcli_only_all_equal_ends_with_zero(ctest_t *test) {
    static const int ENDS[] = {0, 1, 2, 2, 2, 2, 3, 4, 5};
    for (uint32_t status = 0u; status <= (uint32_t)POSTSHADOW_ERR_NO_ZONE; status++) {
        CHECK_EQ_I64(test, postshadow_exit_of((postshadow_status)status), ENDS[status]);
    }
}

static void postshadow_wcli_parse_args_as_and_week(ctest_t *test) {
    postshadow_cli_args parsed;
    char *args[] = {"postshadow", "--as", "10=1", "--week", "2027-01-11", "log.raw", "exp.tsv"};
    char *bad_week[] = {"postshadow", "--week", "2027-01-13", "log.raw", "exp.tsv"};
    postshadow_kit_lines_clear(&wcli_err);
    CHECK(test, postshadow_parse_args(7, args, &parsed, postshadow_kit_lines_sink(&wcli_err)));
    CHECK(test, parsed.options.has_filter_week);
    CHECK_EQ_U64(test, parsed.options.channel_map.count, 1u);
    CHECK_EQ_U64(test, parsed.options.channel_map.export_of_log[9], 1u);
    postshadow_kit_lines_clear(&wcli_err);
    CHECK(test, !postshadow_parse_args(5, bad_week, &parsed, postshadow_kit_lines_sink(&wcli_err)));
    CHECK(test, postshadow_kit_lines_contain(&wcli_err, "2027-01-11"));
}

CTEST_SUITE("postshadow_weekly_cli",
            {"match_and_diffs", postshadow_wcli_match_and_diffs},
            {"no_record_and_inputs_unchanged", postshadow_wcli_no_record_and_inputs_unchanged},
            {"event_posted_the_week_before", postshadow_wcli_event_posted_the_week_before},
            {"not_planned_is_no_match", postshadow_wcli_not_planned_is_no_match},
            {"nothing_compared_is_no_success", postshadow_wcli_nothing_compared_is_no_success},
            {"planned_twice_is_told", postshadow_wcli_planned_twice_is_told},
            {"sent_but_closed_here_is_left_over", postshadow_wcli_sent_but_closed_here_is_left_over},
            {"an_hour_is_told_in_minutes", postshadow_wcli_an_hour_is_told_in_minutes},
            {"week_where_the_other_was_silent", postshadow_wcli_week_where_the_other_was_silent},
            {"no_zone_is_an_error", postshadow_wcli_no_zone_is_an_error},
            {"only_all_equal_ends_with_zero", postshadow_wcli_only_all_equal_ends_with_zero},
            {"parse_args_as_and_week", postshadow_wcli_parse_args_as_and_week})
