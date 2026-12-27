#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "tools/postshadow/src/postshadow_internal.h"
#include "tools/postshadow/tests/postshadow_test_kit.h"

enum {
    WTEST_MAX_EXPORT_BYTES = 327680,
    WTEST_REMINDER_LEN = 98
};

static posts_state wtest_posts;
static schedule_state wtest_sched;
static postshadow_work wtest_work;
static postshadow_kit_lines wtest_out;
static postshadow_kit_lines wtest_err;
static unsigned char wtest_buf[WTEST_MAX_EXPORT_BYTES];

static void postshadow_wtest_reset(void) {
    memset(&wtest_posts, 0, sizeof wtest_posts);
    schedule_init(&wtest_sched);
    postshadow_kit_lines_clear(&wtest_out);
    postshadow_kit_lines_clear(&wtest_err);
}

typedef struct postshadow_wtest_spec {
    uint32_t slot;
    uint8_t tag;
    uint8_t channel;
    bool has_due;
    uint8_t reserved;
    int64_t due_utc;
    const char *text;
} postshadow_wtest_spec;

static void postshadow_wtest_put_post(const postshadow_wtest_spec *spec) {
    posts_entry *entry = &wtest_posts.entries[spec->slot];
    size_t text_len = strlen(spec->text);
    memset(entry, 0, sizeof *entry);
    entry->post_id[0] = 0x30u;
    entry->post_id[15] = spec->tag;
    entry->event_id[15] = spec->tag;
    posting_approval_mark_no_event(entry->event_id);
    entry->channel = spec->channel;
    entry->lang[0] = 'e';
    entry->lang[1] = 'n';
    entry->brand = 1u;
    entry->revision = 1u;
    entry->state = spec->has_due ? EDITORIAL_POST_SCHEDULED_STATE : EDITORIAL_POST_DRAFT;
    entry->due_utc = spec->has_due ? spec->due_utc : 0;
    entry->text_bytes = (uint16_t)text_len;
    if (text_len > 0) memcpy(wtest_posts.texts[spec->slot], spec->text, text_len);
}

static bool postshadow_wtest_run(const posting_zone_setting *zone, const char *export_text,
                                 const postshadow_options *options) {
    size_t length = strlen(export_text);
    postshadow_log_view view = {&wtest_posts, &wtest_sched, zone};
    postshadow_print_ctx ctx;
    if (length > sizeof wtest_buf) return false;
    if (length > 0) memcpy(wtest_buf, export_text, length);
    if (!postshadow_export_parse(&wtest_work.exported, wtest_buf, length,
                                 postshadow_kit_lines_sink(&wtest_err))) {
        return false;
    }
    postshadow_compare_view(&view, options, &wtest_work);
    ctx = (postshadow_print_ctx){&wtest_work.report, &wtest_posts, &wtest_work, options,
                                 postshadow_kit_lines_sink(&wtest_out)};
    return postshadow_print_report(&ctx);
}

static posting_zone_setting postshadow_wtest_eu_zone(void) {
    return (posting_zone_setting){
        .std_offset_s = 3600,
        .dst_offset_s = 7200,
        .dst_start_month = 3u,
        .dst_start_hour_utc = 1u,
        .dst_end_month = 10u,
        .dst_end_hour_utc = 1u,
    };
}

static void postshadow_wtest_sunday_monday_local_boundary(ctest_t *test) {
    posting_zone_setting zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    postshadow_options options;
    const char *exp =
        "telegram\t-\t2027-01-17T22:00:00Z\ten\tNext week\t\n"
        "telegram\t-\t2027-01-17T21:59:59Z\ten\tThis week\t\n";
    postshadow_default_options(&options);
    postshadow_wtest_reset();
    postshadow_wtest_put_post(&(postshadow_wtest_spec){0u, 1u, 1u, true, 0, 1800223199, "This week"});
    postshadow_wtest_put_post(&(postshadow_wtest_spec){1u, 2u, 1u, true, 0, 1800223200, "Next week"});
    CHECK(test, postshadow_wtest_run(&zone, exp, &options));
    CHECK_EQ_U64(test, wtest_work.report.total.match, 2u);
    CHECK_EQ_U64(test, wtest_work.report.non_matching, 0u);
    CHECK_EQ_U64(test, wtest_work.report.weekly_compared, 2u);
}

static void postshadow_wtest_dst_and_new_year_weeks(ctest_t *test) {
    posting_zone_setting europe = postshadow_wtest_eu_zone();
    int32_t mon_spring_before = 0;
    int32_t mon_spring_after = 0;
    int32_t mon_fall_before = 0;
    int32_t mon_fall_after = 0;
    int32_t mon_newyear_old = 0;
    int32_t mon_newyear_new = 0;
    char date_buf[11];
    CHECK(test, postshadow_week_monday_from_utc(&europe, 1774821599, &mon_spring_before));
    CHECK(test, postshadow_week_monday_from_utc(&europe, 1774821600, &mon_spring_after));
    CHECK(test, postshadow_week_monday_from_utc(&europe, 1792969199, &mon_fall_before));
    CHECK(test, postshadow_week_monday_from_utc(&europe, 1792969200, &mon_fall_after));
    CHECK(test, postshadow_week_monday_from_utc(&europe, 1798759800, &mon_newyear_old));
    CHECK(test, postshadow_week_monday_from_utc(&europe, 1798761600, &mon_newyear_new));
    postshadow_format_date(mon_spring_before, date_buf);
    CHECK_EQ_STR(test, date_buf, "2026-03-23");
    postshadow_format_date(mon_spring_after, date_buf);
    CHECK_EQ_STR(test, date_buf, "2026-03-30");
    postshadow_format_date(mon_fall_before, date_buf);
    CHECK_EQ_STR(test, date_buf, "2026-10-19");
    postshadow_format_date(mon_fall_after, date_buf);
    CHECK_EQ_STR(test, date_buf, "2026-10-26");
    CHECK_EQ_I64(test, mon_newyear_old, mon_newyear_new);
    postshadow_format_date(mon_newyear_old, date_buf);
    CHECK_EQ_STR(test, date_buf, "2026-12-28");
}

static void postshadow_wtest_nearest_and_ties(ctest_t *test) {
    posting_zone_setting utc = {0};
    postshadow_options options;
    const char *near_exp = "telegram\t-\t2027-01-15T11:00:00Z\ten\tLater\t\n";
    const char *tie_exp = "telegram\t-\t2027-01-15T10:00:00Z\ten\tEarlier\t\n";
    postshadow_default_options(&options);
    options.tolerance_s = 7200u;
    postshadow_wtest_reset();
    postshadow_wtest_put_post(&(postshadow_wtest_spec){0u, 1u, 1u, true, 0, 1800000000, "Earlier"});
    postshadow_wtest_put_post(&(postshadow_wtest_spec){1u, 2u, 1u, true, 0, 1800014400, "Later"});
    CHECK(test, postshadow_wtest_run(&utc, near_exp, &options));
    CHECK_EQ_U64(test, wtest_work.report.total.match, 1u);
    CHECK_EQ_U64(test, wtest_work.report.total.extra, 1u);
    postshadow_kit_lines_clear(&wtest_out);
    CHECK(test, postshadow_wtest_run(&utc, tie_exp, &options));
    CHECK_EQ_U64(test, wtest_work.report.total.match, 1u);
    CHECK_EQ_U64(test, wtest_work.report.total.extra, 1u);
}

static void postshadow_wtest_equal_due_uses_lower_post_id(ctest_t *test) {
    posting_zone_setting utc = {0};
    postshadow_options options;
    const char *exp = "telegram\t-\t2027-01-15T10:00:00Z\ten\tLowId\t\n";
    postshadow_default_options(&options);
    postshadow_wtest_reset();
    postshadow_wtest_put_post(&(postshadow_wtest_spec){0u, 9u, 1u, true, 0, 1800007200, "HighId"});
    postshadow_wtest_put_post(&(postshadow_wtest_spec){1u, 2u, 1u, true, 0, 1800007200, "LowId"});
    CHECK(test, postshadow_wtest_run(&utc, exp, &options));
    CHECK_EQ_U64(test, wtest_work.report.total.match, 1u);
    CHECK_EQ_U64(test, wtest_work.report.total.extra, 1u);
}

static void postshadow_wtest_one_post_per_record_and_no_fallback(ctest_t *test) {
    posting_zone_setting utc = {0};
    postshadow_options options;
    const char *exp =
        "telegram\t-\t2027-01-15T10:00:00Z\ten\tPlanned\t\n"
        "telegram\t-\t2027-01-15T11:00:00Z\ten\tSecond\t\n";
    postshadow_default_options(&options);
    postshadow_wtest_reset();
    postshadow_wtest_put_post(&(postshadow_wtest_spec){0u, 1u, 1u, true, 0, 1800007200, "Planned"});
    postshadow_wtest_put_post(&(postshadow_wtest_spec){1u, 2u, 1u, false, 0, 0, "Unplanned"});
    CHECK(test, postshadow_wtest_run(&utc, exp, &options));
    CHECK_EQ_U64(test, wtest_work.report.total.match, 1u);
    CHECK_EQ_U64(test, wtest_work.report.total.missing, 1u);
    CHECK_EQ_U64(test, wtest_work.report.total.extra, 0u);
}

static void postshadow_wtest_unplanned_used_when_no_planned(ctest_t *test) {
    posting_zone_setting utc = {0};
    postshadow_options options;
    const char *exp = "telegram\t-\t2027-01-15T10:00:00Z\ten\tDraftOnly\t\n";
    postshadow_default_options(&options);
    postshadow_wtest_reset();
    postshadow_wtest_put_post(&(postshadow_wtest_spec){0u, 5u, 1u, false, 0, 0, "Other"});
    postshadow_wtest_put_post(&(postshadow_wtest_spec){1u, 2u, 1u, false, 0, 0, "DraftOnly"});
    CHECK(test, postshadow_wtest_run(&utc, exp, &options));
    CHECK_EQ_U64(test, wtest_work.report.pairs[0].diff_mask, POSTSHADOW_DIFF_NOT_PLANNED);
    CHECK_EQ_U64(test, wtest_work.report.total.extra, 0u);
    CHECK_EQ_U64(test, wtest_work.report.left_here, 1u);
}

static void postshadow_wtest_channel_map_and_direction(ctest_t *test) {
    posting_zone_setting utc = {0};
    postshadow_options options;
    const char *exp = "telegram\t-\t2027-01-15T10:00:00Z\ten\tTrial\t\n";
    postshadow_default_options(&options);
    postshadow_wtest_reset();
    postshadow_wtest_put_post(&(postshadow_wtest_spec){0u, 1u, 10u, true, 0, 1800007200, "Trial"});
    CHECK(test, postshadow_parse_channel_map_arg("10=1", &options.channel_map,
                                                 postshadow_kit_lines_sink(&wtest_err)));
    CHECK(test, postshadow_wtest_run(&utc, exp, &options));
    CHECK_EQ_U64(test, wtest_work.report.total.match, 1u);
    CHECK(test, postshadow_kit_lines_contain(&wtest_out, "channel_10->telegram"));
    postshadow_default_options(&options);
    postshadow_kit_lines_clear(&wtest_out);
    CHECK(test, postshadow_parse_channel_map_arg("1=10", &options.channel_map,
                                                 postshadow_kit_lines_sink(&wtest_err)));
    CHECK(test, postshadow_wtest_run(&utc, exp, &options));
    CHECK_EQ_U64(test, wtest_work.report.total.match, 0u);
    CHECK_EQ_U64(test, wtest_work.report.total.missing, 1u);
}

static void postshadow_wtest_extra_only_in_record_weeks(ctest_t *test) {
    posting_zone_setting utc = {0};
    postshadow_options options;
    const char *exp = "telegram\t-\t2027-01-15T10:00:00Z\ten\tMatch\t\n";
    postshadow_default_options(&options);
    postshadow_wtest_reset();
    postshadow_wtest_put_post(&(postshadow_wtest_spec){0u, 1u, 1u, true, 0, 1800007200, "Match"});
    postshadow_wtest_put_post(&(postshadow_wtest_spec){1u, 2u, 1u, true, 0, 1800000000, "SameWeekExtra"});
    postshadow_wtest_put_post(&(postshadow_wtest_spec){2u, 3u, 1u, true, 0, 1800266400, "NextWeekNotExtra"});
    postshadow_wtest_put_post(&(postshadow_wtest_spec){3u, 4u, 1u, false, 0, 0, "UnplannedNotExtra"});
    CHECK(test, postshadow_wtest_run(&utc, exp, &options));
    CHECK_EQ_U64(test, wtest_work.report.total.match, 1u);
    CHECK_EQ_U64(test, wtest_work.report.total.extra, 1u);
}

static void postshadow_wtest_week_filter_and_reminder(ctest_t *test) {
    posting_zone_setting utc = {0};
    postshadow_options options;
    const char *exp =
        "telegram\t-\t2027-01-15T10:00:00Z\ten\tInWeek\t\n"
        "telegram\t-\t2027-01-18T10:00:00Z\ten\tOutWeek\t\n";
    const char *note =
        "look at the phone: the picture, the links and the order of the nights are not compared by this tool";
    postshadow_default_options(&options);
    postshadow_wtest_reset();
    postshadow_wtest_put_post(&(postshadow_wtest_spec){0u, 1u, 1u, true, 0, 1800007200, "InWeek"});
    postshadow_wtest_put_post(&(postshadow_wtest_spec){1u, 2u, 1u, true, 0, 1800266400, "OutOther"});
    CHECK(test, postshadow_parse_week_arg("2027-01-11", &options.filter_week_day,
                                          postshadow_kit_lines_sink(&wtest_err)));
    options.has_filter_week = true;
    CHECK(test, postshadow_wtest_run(&utc, exp, &options));
    CHECK_EQ_U64(test, wtest_work.report.total.match, 1u);
    CHECK_EQ_U64(test, wtest_work.report.total.extra, 0u);
    CHECK(test, postshadow_kit_lines_contain(&wtest_out, note));
    options.counts_only = true;
    postshadow_kit_lines_clear(&wtest_out);
    CHECK(test, postshadow_wtest_run(&utc, exp, &options));
    CHECK(test, postshadow_kit_lines_contain(&wtest_out, note));
    CHECK_EQ_U64(test, wtest_work.report.outside_week, 1u);
}

static void postshadow_wtest_post_without_a_date_is_still_found(ctest_t *test) {
    posting_zone_setting zone = postshadow_wtest_eu_zone();
    postshadow_options options;
    const char *exp = "telegram\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\ten\tFar away\t\n";
    postshadow_default_options(&options);
    postshadow_wtest_reset();
    postshadow_wtest_put_post(&(postshadow_wtest_spec){0u, 1u, 1u, false, 0, 0, "Far away"});
    memset(wtest_posts.entries[0].event_id, 0, EDITORIAL_ID_BYTES);
    wtest_posts.entries[0].event_id[0] = 0x20u;
    wtest_posts.entries[0].event_id[15] = 1u;
    wtest_posts.entries[0].event_start_utc = INT64_MAX;
    CHECK(test, postshadow_wtest_run(&zone, exp, &options));
    CHECK_EQ_U64(test, wtest_work.report.pairs[0].diff_mask, POSTSHADOW_DIFF_NOT_PLANNED);
    CHECK_EQ_U64(test, wtest_work.report.total.missing, 0u);
}

static void postshadow_wtest_a_closed_round_up_excuses_one_record(ctest_t *test) {
    posting_zone_setting utc = {0};
    postshadow_options options;
    const char *one = "telegram\t-\t2027-01-15T10:00:00Z\ten\tRound-up\t\n";
    const char *two = "telegram\t-\t2027-01-15T10:00:00Z\ten\tRound-up\t\ntelegram\t-\t2027-01-16T10:00:00Z\ten\tRound-up\t\n";
    const char *other = "telegram\t-\t2027-01-15T10:00:00Z\ten\tOther words\t\n";
    postshadow_default_options(&options);
    postshadow_wtest_reset();
    postshadow_wtest_put_post(&(postshadow_wtest_spec){0u, 1u, 1u, false, 0, 0, "Round-up"});
    wtest_posts.entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    CHECK(test, postshadow_wtest_run(&utc, one, &options));
    CHECK_EQ_I64(test, postshadow_status_of(&wtest_work.report), POSTSHADOW_LEFT_OVER);
    CHECK(test, postshadow_wtest_run(&utc, other, &options));
    CHECK_EQ_I64(test, postshadow_status_of(&wtest_work.report), POSTSHADOW_DIFF);
    CHECK(test, postshadow_wtest_run(&utc, two, &options));
    CHECK_EQ_U64(test, wtest_work.report.sent_but_closed, 1u);
    CHECK_EQ_I64(test, postshadow_status_of(&wtest_work.report), POSTSHADOW_DIFF);
    wtest_posts.entries[0].due_utc = 1800007200;
    CHECK(test, postshadow_wtest_run(&utc, other, &options));
    CHECK_EQ_I64(test, postshadow_status_of(&wtest_work.report), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, wtest_work.report.pairs[0].diff_mask, POSTSHADOW_DIFF_MISSING | POSTSHADOW_DIFF_CLOSED);
    wtest_posts.entries[0].due_utc = 1800007200 + 7 * 86400;
    CHECK(test, postshadow_wtest_run(&utc, one, &options));
    CHECK_EQ_I64(test, postshadow_status_of(&wtest_work.report), POSTSHADOW_DIFF);
}

static void postshadow_wtest_reads_the_line_of_the_helper(ctest_t *test) {
    const char *line = "telegram\t-\t2027-01-15T10:00:00Z\ten\tAmber Beats\\n\\tround\\\\up ❤\\r\\n\tposter-week\n";
    const char *text = "Amber Beats\n\tround\\up ❤\r\n";
    postshadow_wtest_reset();
    CHECK(test, postshadow_export_parse(&wtest_work.exported, (const unsigned char *)line, strlen(line),
                                        postshadow_kit_lines_sink(&wtest_err)));
    CHECK_EQ_U64(test, wtest_work.exported.count, 1u);
    CHECK_EQ_U64(test, wtest_work.exported.records[0].is_weekly, 1u);
    CHECK_EQ_I64(test, wtest_work.exported.records[0].published_utc, 1800007200);
    CHECK_EQ_MEM(test, wtest_work.exported.texts[0], wtest_work.exported.records[0].text_bytes, text, strlen(text));
}

static void postshadow_wtest_check_export_refusals(ctest_t *test) {
    const char *zero_exp = "telegram\t00000000000000000000000000000000\t2027-01-15T10:00:00Z\ten\tBad\t\n";
    const char *dup_exp =
        "telegram\t-\t2027-01-15T10:00:00Z\ten\tFirst\t\n"
        "telegram\t-\t2027-01-15T10:00:00Z\ten\tSecond\t\n";
    CHECK(test, !postshadow_export_parse(&wtest_work.exported, (const unsigned char *)zero_exp, strlen(zero_exp),
                                         postshadow_kit_lines_sink(&wtest_err)));
    CHECK(test, postshadow_kit_lines_contain(&wtest_err, "use -"));
    postshadow_kit_lines_clear(&wtest_err);
    CHECK(test, !postshadow_export_parse(&wtest_work.exported, (const unsigned char *)dup_exp, strlen(dup_exp),
                                         postshadow_kit_lines_sink(&wtest_err)));
    CHECK(test, postshadow_kit_lines_contain(&wtest_err, "duplicate record"));
}

static void postshadow_wtest_check_week_refusals(ctest_t *test) {
    int32_t monday = 0;
    CHECK(test, !postshadow_parse_week_arg("2027-01-13", &monday, postshadow_kit_lines_sink(&wtest_err)));
    CHECK(test, postshadow_kit_lines_contain(&wtest_err, "2027-01-11"));
    postshadow_kit_lines_clear(&wtest_err);
    CHECK(test, !postshadow_parse_week_arg("1970-01-01", &monday, postshadow_kit_lines_sink(&wtest_err)));
    CHECK(test, postshadow_kit_lines_contain(&wtest_err, "1969-12-29"));
}

static void postshadow_wtest_check_map_refusals(ctest_t *test) {
    postshadow_channel_map map;
    memset(&map, 0, sizeof map);
    postshadow_kit_lines_clear(&wtest_err);
    CHECK(test, !postshadow_parse_channel_map_arg("0=1", &map, postshadow_kit_lines_sink(&wtest_err)));
    CHECK(test, postshadow_kit_lines_contain(&wtest_err, "1..16"));
    CHECK(test, !postshadow_parse_channel_map_arg("1=17", &map, postshadow_kit_lines_sink(&wtest_err)));
    CHECK(test, postshadow_parse_channel_map_arg("10=1", &map, postshadow_kit_lines_sink(&wtest_err)));
    CHECK(test, !postshadow_parse_channel_map_arg("10=2", &map, postshadow_kit_lines_sink(&wtest_err)));
    CHECK(test, postshadow_kit_lines_contain(&wtest_err, "duplicate"));
}

static void postshadow_wtest_refusal_sentences(ctest_t *test) {
    postshadow_wtest_reset();
    postshadow_wtest_check_export_refusals(test);
    postshadow_kit_lines_clear(&wtest_err);
    postshadow_wtest_check_week_refusals(test);
    postshadow_wtest_check_map_refusals(test);
}

static void postshadow_wtest_channel_map_limit_16(ctest_t *test) {
    postshadow_channel_map map;
    char spec[8];
    memset(&map, 0, sizeof map);
    postshadow_kit_lines_clear(&wtest_err);
    for (uint8_t channel = 1u; channel <= 16u; channel++) {
        (void)snprintf(spec, sizeof spec, "%u=%u", (unsigned)channel, (unsigned)(17u - channel));
        CHECK(test, postshadow_parse_channel_map_arg(spec, &map, postshadow_kit_lines_sink(&wtest_err)));
    }
    CHECK_EQ_U64(test, map.count, 16u);
    CHECK(test, !postshadow_parse_channel_map_arg("1=1", &map, postshadow_kit_lines_sink(&wtest_err)));
}

static size_t postshadow_wtest_build_weekly_rows(uint32_t total_rows) {
    size_t used = 0;
    for (uint32_t index = 0; index < total_rows; index++) {
        uint32_t hour = (index / 60u) % 24u;
        uint32_t minute = index % 60u;
        uint32_t day = 11u + (index / 1440u);
        int wrote = snprintf((char *)wtest_buf + used, sizeof wtest_buf - used,
                             "telegram\t-\t2027-01-%02uT%02u:%02u:00Z\ten\tW\t\n",
                             (unsigned)day, (unsigned)hour, (unsigned)minute);
        if (wrote <= 0 || (size_t)wrote >= sizeof wtest_buf - used) return 0;
        used += (size_t)wrote;
    }
    return used;
}

static void postshadow_wtest_fill_2048_same_week(void) {
    for (uint32_t slot = 0; slot < 2048u; slot++) {
        posts_entry *entry = &wtest_posts.entries[slot];
        memset(entry, 0, sizeof *entry);
        entry->post_id[0] = 0x40u;
        entry->post_id[14] = (uint8_t)((slot >> 8) & 0xffu);
        entry->post_id[15] = (uint8_t)(slot & 0xffu);
        entry->event_id[14] = (uint8_t)((slot >> 8) & 0xffu);
        entry->event_id[15] = (uint8_t)(slot & 0xffu);
        posting_approval_mark_no_event(entry->event_id);
        entry->channel = 1u;
        entry->lang[0] = 'e';
        entry->lang[1] = 'n';
        entry->brand = 1u;
        entry->revision = 1u;
        entry->state = EDITORIAL_POST_SCHEDULED_STATE;
        entry->due_utc = 1799625600;
        entry->text_bytes = 1u;
        wtest_posts.texts[slot][0] = 'W';
    }
}

static void postshadow_wtest_hostile_same_id_steps_bounded(ctest_t *test) {
    posting_zone_setting utc = {0};
    postshadow_options options;
    size_t len = postshadow_wtest_build_weekly_rows(4096u);
    postshadow_log_view view = {&wtest_posts, &wtest_sched, &utc};
    postshadow_default_options(&options);
    options.tolerance_s = 7u * 86400u;
    postshadow_wtest_reset();
    CHECK(test, len > 0);
    postshadow_wtest_fill_2048_same_week();
    CHECK(test, postshadow_export_parse(&wtest_work.exported, wtest_buf, len,
                                        postshadow_kit_lines_sink(&wtest_err)));
    CHECK(test, wtest_work.exported.dup_probes <= 4096u * 8u);
    postshadow_compare_view(&view, &options, &wtest_work);
    CHECK(test, wtest_work.match_steps <= 25000u);
    CHECK_EQ_U64(test, wtest_work.report.total.match, 2048u);
    CHECK_EQ_U64(test, wtest_work.report.total.missing, 2048u);
}

CTEST_SUITE("postshadow_weekly",
            {"sunday_monday_local_boundary", postshadow_wtest_sunday_monday_local_boundary},
            {"dst_and_new_year_weeks", postshadow_wtest_dst_and_new_year_weeks},
            {"nearest_and_ties", postshadow_wtest_nearest_and_ties},
            {"equal_due_uses_lower_post_id", postshadow_wtest_equal_due_uses_lower_post_id},
            {"one_post_per_record_and_no_fallback", postshadow_wtest_one_post_per_record_and_no_fallback},
            {"unplanned_used_when_no_planned", postshadow_wtest_unplanned_used_when_no_planned},
            {"channel_map_and_direction", postshadow_wtest_channel_map_and_direction},
            {"extra_only_in_record_weeks", postshadow_wtest_extra_only_in_record_weeks},
            {"week_filter_and_reminder", postshadow_wtest_week_filter_and_reminder},
            {"post_without_a_date_is_still_found", postshadow_wtest_post_without_a_date_is_still_found},
            {"a_closed_round_up_excuses_one_record", postshadow_wtest_a_closed_round_up_excuses_one_record},
            {"reads_the_line_of_the_helper", postshadow_wtest_reads_the_line_of_the_helper},
            {"refusal_sentences", postshadow_wtest_refusal_sentences},
            {"channel_map_limit_16", postshadow_wtest_channel_map_limit_16},
            {"hostile_same_id_steps_bounded", postshadow_wtest_hostile_same_id_steps_bounded})
