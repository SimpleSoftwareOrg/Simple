#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "tools/postshadow/src/postshadow_internal.h"
#include "tools/postshadow/tests/postshadow_test_kit.h"

enum { HELD_ROWS_BYTES = 327680 };

static postshadow_kit_lines held_out;
static postshadow_kit_lines held_saved_out;
static postshadow_kit_lines held_err;
static unsigned char held_exp_bytes[4096];
static posts_state held_posts;
static schedule_state held_sched;
static postshadow_work held_work;
static unsigned char held_rows[HELD_ROWS_BYTES];

static postshadow_status postshadow_held_run(const char *export_text, const postshadow_options *opts) {
    postshadow_run_args args;
    size_t length = strlen(export_text);
    postshadow_kit_lines_clear(&held_out);
    postshadow_kit_lines_clear(&held_err);
    if (length > 0) memcpy(held_exp_bytes, export_text, length);
    args = (postshadow_run_args){
        .log_source = postshadow_kit_log_source(),
        .export_data = held_exp_bytes,
        .export_size = length,
        .options = opts,
        .out_sink = postshadow_kit_lines_sink(&held_out),
        .err_sink = postshadow_kit_lines_sink(&held_err),
    };
    return postshadow_run_memory(&args, postshadow_kit_work());
}

static uint32_t postshadow_held_line_count(const postshadow_kit_lines *lines, const char *needle) {
    uint32_t count = 0;
    core_str_t target = core_str_from_cstr(needle);
    for (size_t index = 0; index < lines->count; index++) {
        core_str_t line = {lines->data + lines->offsets[index], lines->lengths[index]};
        if (core_str_find(line, target) != CORE_NPOS) count += 1u;
    }
    return count;
}

static void postshadow_held_seed_event_stale(ctest_t *test, uint8_t channel) {
    postshadow_kit_draft draft = {.event_tag = 1u, .channel = channel, .lang = {'e', 'n'},
                                  .event_start_utc = 1800439200, .text = "Stale words", .mark_stale = true};
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_draft(&draft));
    CHECK(test, postshadow_kit_finish_log());
}

static void postshadow_held_seed_weekly_stale(ctest_t *test, uint8_t channel, int64_t due_utc) {
    postshadow_kit_weekly weekly = {.event_tag = 1u, .channel = channel, .lang = {'e', 'n'},
                                     .text = "Stale round-up", .schedule = true, .due_utc = due_utc,
                                     .mark_stale = true};
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_weekly_draft(&weekly));
    CHECK(test, postshadow_kit_finish_log());
}

static void postshadow_held_seed_withdrawn_and_stale(ctest_t *test) {
    postshadow_kit_draft withdrawn = {.event_tag = 2u, .channel = 1u, .post_id_tag = 1u, .lang = {'e', 'n'},
                                      .event_start_utc = 1800439200, .text = "Night show", .withdraw = true};
    postshadow_kit_draft stale = {.event_tag = 2u, .channel = 1u, .post_id_tag = 2u, .lang = {'e', 'n'},
                                  .event_start_utc = 1800439200, .text = "Night show", .mark_stale = true};
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_draft(&withdrawn));
    CHECK(test, postshadow_kit_add_draft(&stale));
    CHECK(test, postshadow_kit_finish_log());
}

static void postshadow_held_event_stale_is_named(ctest_t *test) {
    const char *export_text =
        "telegram\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\ten\tOther words\t\n";
    postshadow_options opts;
    postshadow_default_options(&opts);
    opts.show_text = true;
    CHECK(test, postshadow_parse_channel_map_arg("10=1", &opts.channel_map, postshadow_kit_lines_sink(&held_err)));
    postshadow_held_seed_event_stale(test, 10u);
    CHECK_EQ_I64(test, postshadow_held_run(export_text, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.held_here, 1u);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.missing, 1u);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.text_differs, 0u);
    CHECK(test, postshadow_kit_lines_contain(&held_out,
        "channel_10->telegram en missing,held_here held_post=1000000000000000000000000a656e01"));
    CHECK(test, !postshadow_kit_lines_contain(&held_out, "  published:"));
}

static void postshadow_held_event_other_key_is_plain_missing(ctest_t *test) {
    const char *other_lang =
        "telegram\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\tbg\tOther words\t\n";
    const char *other_channel =
        "viber\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\ten\tOther words\t\n";
    postshadow_options opts;
    postshadow_default_options(&opts);
    CHECK(test, postshadow_parse_channel_map_arg("10=1", &opts.channel_map, postshadow_kit_lines_sink(&held_err)));
    postshadow_held_seed_event_stale(test, 10u);
    CHECK_EQ_I64(test, postshadow_held_run(other_lang, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.held_here, 0u);
    CHECK(test, postshadow_kit_lines_contain(&held_out, "channel_10->telegram bg missing"));
    CHECK(test, !postshadow_kit_lines_contain(&held_out, "held_here"));
    CHECK_EQ_I64(test, postshadow_held_run(other_channel, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.held_here, 0u);
    CHECK(test, postshadow_kit_lines_contain(&held_out, "viber en missing"));
    CHECK(test, !postshadow_kit_lines_contain(&held_out, "held_here"));
}

static void postshadow_held_weekly_stale_is_named(ctest_t *test) {
    const char *export_text = "telegram\t-\t2027-01-15T10:00:00Z\ten\tPublished other\t\n";
    postshadow_options opts;
    postshadow_default_options(&opts);
    CHECK(test, postshadow_parse_channel_map_arg("10=1", &opts.channel_map, postshadow_kit_lines_sink(&held_err)));
    postshadow_held_seed_weekly_stale(test, 10u, 1800007200);
    CHECK_EQ_I64(test, postshadow_held_run(export_text, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.held_here, 1u);
    CHECK(test, postshadow_kit_lines_contain(&held_out,
        "- channel_10->telegram en missing,held_here held_post=1100000000000000000000000a656e01"));
}

static void postshadow_held_weekly_other_week_is_plain_missing(ctest_t *test) {
    const char *export_text = "telegram\t-\t2027-01-15T10:00:00Z\ten\tPublished other\t\n";
    postshadow_options opts;
    postshadow_default_options(&opts);
    CHECK(test, postshadow_parse_channel_map_arg("10=1", &opts.channel_map, postshadow_kit_lines_sink(&held_err)));
    postshadow_held_seed_weekly_stale(test, 10u, 1800007200 + 7 * 86400);
    CHECK_EQ_I64(test, postshadow_held_run(export_text, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.held_here, 0u);
    CHECK(test, postshadow_kit_lines_contain(&held_out, "missing"));
    CHECK(test, !postshadow_kit_lines_contain(&held_out, "held_here"));
}

static void postshadow_held_active_post_wins_over_stale(ctest_t *test) {
    const char *export_text =
        "telegram\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\ten\tActive words\t\n";
    postshadow_kit_draft active = {.event_tag = 1u, .channel = 1u, .post_id_tag = 1u, .lang = {'e', 'n'},
                                   .event_start_utc = 1800439200, .text = "Active words",
                                   .schedule = true, .due_utc = 1800007200};
    postshadow_kit_draft stale = {.event_tag = 1u, .channel = 1u, .post_id_tag = 2u, .lang = {'e', 'n'},
                                  .event_start_utc = 1800439200, .text = "Stale words", .mark_stale = true};
    postshadow_options opts;
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_draft(&stale));
    CHECK(test, postshadow_kit_add_draft(&active));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_held_run(export_text, &opts), POSTSHADOW_OK);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.match, 1u);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.held_here, 0u);
    CHECK(test, !postshadow_kit_lines_contain(&held_out, "held_here"));
}

static void postshadow_held_one_stale_serves_one_record(ctest_t *test) {
    const char *export_text =
        "telegram\t-\t2027-01-15T10:00:00Z\ten\tFirst\t\n"
        "telegram\t-\t2027-01-15T11:00:00Z\ten\tSecond\t\n";
    postshadow_options opts;
    postshadow_default_options(&opts);
    postshadow_held_seed_weekly_stale(test, 1u, 1800007200);
    CHECK_EQ_I64(test, postshadow_held_run(export_text, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.held_here, 1u);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.missing, 2u);
    CHECK_EQ_U64(test, postshadow_held_line_count(&held_out, "held_here"), 1u);
    CHECK(test, postshadow_kit_lines_contain(&held_out,
        "missing,held_here held_post=11000000000000000000000001656e01"));
    CHECK(test, postshadow_kit_lines_contain(&held_out, "- telegram en missing day=2027-01-15"));
}

static void postshadow_held_person_closed_same_words_wins(ctest_t *test) {
    const char *export_text =
        "telegram\t20000000000000000000000000000002\t2027-01-15T10:00:00Z\ten\tNight show\t\n";
    postshadow_options opts;
    postshadow_default_options(&opts);
    postshadow_held_seed_withdrawn_and_stale(test);
    CHECK_EQ_I64(test, postshadow_held_run(export_text, &opts), POSTSHADOW_LEFT_OVER);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.held_here, 0u);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.sent_but_closed, 1u);
    CHECK(test, postshadow_kit_lines_contain(&held_out,
        "telegram en missing,closed_here closed_post=10000000000000000000000001656e01"));
    CHECK(test, !postshadow_kit_lines_contain(&held_out, "held_here"));
}

static void postshadow_held_person_closed_other_words_leaves_stale_held(ctest_t *test) {
    const char *export_text =
        "telegram\t20000000000000000000000000000002\t2027-01-15T10:00:00Z\ten\tOther words\t\n";
    postshadow_options opts;
    postshadow_default_options(&opts);
    postshadow_held_seed_withdrawn_and_stale(test);
    CHECK_EQ_I64(test, postshadow_held_run(export_text, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.held_here, 1u);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.sent_but_closed, 0u);
    CHECK(test, postshadow_kit_lines_contain(&held_out,
        "telegram en missing,held_here held_post=10000000000000000000000001656e02"));
    CHECK(test, !postshadow_kit_lines_contain(&held_out, "closed_here"));
}

static void postshadow_held_counts_only_prints_number_without_post_id(ctest_t *test) {
    const char *export_text =
        "telegram\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\ten\tOther words\t\n";
    const char *words = "1 published records have a post here that was held, because its event changed or its yes ended: "
                        "Simple would have sent nothing";
    postshadow_options opts;
    postshadow_default_options(&opts);
    opts.counts_only = true;
    CHECK(test, postshadow_parse_channel_map_arg("10=1", &opts.channel_map, postshadow_kit_lines_sink(&held_err)));
    postshadow_held_seed_event_stale(test, 10u);
    CHECK_EQ_I64(test, postshadow_held_run(export_text, &opts), POSTSHADOW_DIFF);
    CHECK(test, postshadow_kit_lines_contain(&held_out, words));
    CHECK(test, !postshadow_kit_lines_contain(&held_out, "held_post="));
    CHECK(test, !postshadow_kit_lines_contain(&held_out, "1000000000000000000000000a656e01"));
}

static void postshadow_held_export_order_does_not_change_output(ctest_t *test) {
    const char *first =
        "telegram\t-\t2027-01-15T10:00:00Z\ten\tFirst\t\n"
        "telegram\t-\t2027-01-15T11:00:00Z\ten\tSecond\t\n";
    const char *second =
        "telegram\t-\t2027-01-15T11:00:00Z\ten\tSecond\t\n"
        "telegram\t-\t2027-01-15T10:00:00Z\ten\tFirst\t\n";
    postshadow_options opts;
    postshadow_default_options(&opts);
    postshadow_held_seed_weekly_stale(test, 1u, 1800007200);
    CHECK_EQ_I64(test, postshadow_held_run(first, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.held_here, 1u);
    held_saved_out = held_out;
    CHECK_EQ_I64(test, postshadow_held_run(second, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.held_here, 1u);
    CHECK_EQ_U64(test, held_out.count, held_saved_out.count);
    CHECK_EQ_MEM(test, held_out.data, held_out.used, held_saved_out.data, held_saved_out.used);
}

static void postshadow_held_manual_open(void) {
    memset(&held_posts, 0, sizeof held_posts);
    schedule_init(&held_sched);
}

static void postshadow_held_manual_event_entry(uint32_t slot, uint8_t post_tag, uint32_t revision, uint64_t updated_seq) {
    posts_entry *entry = &held_posts.entries[slot];
    memset(entry, 0, sizeof *entry);
    entry->post_id[0] = 0x30u;
    entry->post_id[15] = post_tag;
    entry->event_id[0] = 0x20u;
    entry->event_id[15] = 1u;
    entry->channel = 1u;
    entry->lang[0] = 'e';
    entry->lang[1] = 'n';
    entry->revision = revision;
    entry->updated_seq = updated_seq;
    entry->state = EDITORIAL_POST_STALE_STATE;
    entry->text_bytes = 1u;
    held_posts.texts[slot][0] = 'X';
}

static void postshadow_held_manual_weekly_entry(uint32_t slot, uint8_t post_tag, uint32_t revision, uint64_t updated_seq) {
    posts_entry *entry = &held_posts.entries[slot];
    postshadow_held_manual_event_entry(slot, post_tag, revision, updated_seq);
    memset(entry->event_id, 0, sizeof entry->event_id);
    posting_approval_mark_no_event(entry->event_id);
    entry->event_start_utc = 1800007200;
}

static bool postshadow_held_manual_run(const char *export_text, const postshadow_options *opts) {
    posting_zone_setting zone = {0};
    postshadow_log_view view = {&held_posts, &held_sched, &zone};
    postshadow_print_ctx ctx;
    size_t length = strlen(export_text);
    if (length > sizeof held_exp_bytes) return false;
    if (length > 0) memcpy(held_exp_bytes, export_text, length);
    postshadow_kit_lines_clear(&held_out);
    postshadow_kit_lines_clear(&held_err);
    if (!postshadow_export_parse(&held_work.exported, held_exp_bytes, length,
                                 postshadow_kit_lines_sink(&held_err))) return false;
    postshadow_compare_view(&view, opts, &held_work);
    ctx = (postshadow_print_ctx){&held_work.report, &held_posts, &held_work, opts,
                                 postshadow_kit_lines_sink(&held_out)};
    return postshadow_print_report(&ctx);
}

static void postshadow_held_ranking_uses_revision_and_updated_seq(ctest_t *test) {
    const char *export_text = "telegram\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\ten\tAny\t\n";
    postshadow_options opts;
    postshadow_default_options(&opts);
    postshadow_held_manual_open();
    postshadow_held_manual_event_entry(0u, 1u, 2u, 5u);
    postshadow_held_manual_event_entry(1u, 2u, 2u, 7u);
    postshadow_held_manual_event_entry(2u, 3u, 1u, 99u);
    CHECK(test, postshadow_held_manual_run(export_text, &opts));
    CHECK_EQ_I64(test, postshadow_status_of(&held_work.report), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, held_work.report.held_here, 1u);
    CHECK_EQ_U64(test, held_work.report.pairs[0].post_id[15], 2u);
}

static void postshadow_held_ranking_uses_lower_post_id_on_tie(ctest_t *test) {
    const char *export_text = "telegram\t20000000000000000000000000000001\t2027-01-15T10:00:00Z\ten\tAny\t\n";
    postshadow_options opts;
    postshadow_default_options(&opts);
    postshadow_held_manual_open();
    postshadow_held_manual_event_entry(0u, 5u, 3u, 9u);
    postshadow_held_manual_event_entry(1u, 2u, 3u, 9u);
    CHECK(test, postshadow_held_manual_run(export_text, &opts));
    CHECK_EQ_U64(test, held_work.report.held_here, 1u);
    CHECK_EQ_U64(test, held_work.report.pairs[0].post_id[15], 2u);
}

static void postshadow_held_weekly_ranking_picks_better_stale(ctest_t *test) {
    const char *export_text = "telegram\t-\t2027-01-15T10:00:00Z\ten\tAny\t\n";
    postshadow_options opts;
    postshadow_default_options(&opts);
    postshadow_held_manual_open();
    postshadow_held_manual_weekly_entry(0u, 1u, 1u, 100u);
    postshadow_held_manual_weekly_entry(1u, 5u, 2u, 1u);
    CHECK(test, postshadow_held_manual_run(export_text, &opts));
    CHECK_EQ_U64(test, held_work.report.held_here, 1u);
    CHECK_EQ_U64(test, held_work.report.pairs[0].post_id[15], 5u);
}

static size_t postshadow_held_build_rows(uint32_t total_rows) {
    size_t used = 0;
    for (uint32_t index = 0; index < total_rows; index++) {
        uint32_t hour = (index / 60u) % 24u;
        uint32_t minute = index % 60u;
        uint32_t day = 11u + (index / 1440u);
        int wrote = snprintf((char *)held_rows + used, sizeof held_rows - used,
                             "telegram\t-\t2027-01-%02uT%02u:%02u:00Z\ten\tW\t\n",
                             (unsigned)day, (unsigned)hour, (unsigned)minute);
        if (wrote <= 0 || (size_t)wrote >= sizeof held_rows - used) return 0;
        used += (size_t)wrote;
    }
    return used;
}

static void postshadow_held_fill_2048_stale_weekly(void) {
    for (uint32_t slot = 0; slot < 2048u; slot++) {
        posts_entry *entry = &held_posts.entries[slot];
        memset(entry, 0, sizeof *entry);
        entry->post_id[0] = 0x40u;
        entry->post_id[14] = (uint8_t)((slot >> 8) & 0xffu);
        entry->post_id[15] = (uint8_t)(slot & 0xffu);
        posting_approval_mark_no_event(entry->event_id);
        entry->channel = 1u;
        entry->lang[0] = 'e';
        entry->lang[1] = 'n';
        entry->revision = 1u;
        entry->updated_seq = slot;
        entry->state = EDITORIAL_POST_STALE_STATE;
        entry->event_start_utc = 1800007200;
        entry->text_bytes = 1u;
        held_posts.texts[slot][0] = 'W';
    }
}

static void postshadow_held_hostile_same_week_steps_bounded(ctest_t *test) {
    posting_zone_setting zone = {0};
    postshadow_log_view view = {&held_posts, &held_sched, &zone};
    postshadow_options opts;
    size_t length = postshadow_held_build_rows(4096u);
    postshadow_default_options(&opts);
    postshadow_held_manual_open();
    postshadow_held_fill_2048_stale_weekly();
    CHECK(test, length > 0);
    CHECK(test, postshadow_export_parse(&held_work.exported, held_rows, length,
                                        postshadow_kit_lines_sink(&held_err)));
    postshadow_compare_view(&view, &opts, &held_work);
    CHECK(test, held_work.match_steps <= 25000u);
    CHECK_EQ_U64(test, held_work.report.total.missing, 4096u);
    CHECK_EQ_U64(test, held_work.report.held_here, 2048u);
}

CTEST_SUITE("postshadow_held",
            {"event_stale_is_named", postshadow_held_event_stale_is_named},
            {"event_other_key_is_plain_missing", postshadow_held_event_other_key_is_plain_missing},
            {"weekly_stale_is_named", postshadow_held_weekly_stale_is_named},
            {"weekly_other_week_is_plain_missing", postshadow_held_weekly_other_week_is_plain_missing},
            {"active_post_wins_over_stale", postshadow_held_active_post_wins_over_stale},
            {"one_stale_serves_one_record", postshadow_held_one_stale_serves_one_record},
            {"person_closed_same_words_wins", postshadow_held_person_closed_same_words_wins},
            {"person_closed_other_words_leaves_stale_held", postshadow_held_person_closed_other_words_leaves_stale_held},
            {"counts_only_prints_number_without_post_id", postshadow_held_counts_only_prints_number_without_post_id},
            {"export_order_does_not_change_output", postshadow_held_export_order_does_not_change_output},
            {"ranking_uses_revision_and_updated_seq", postshadow_held_ranking_uses_revision_and_updated_seq},
            {"ranking_uses_lower_post_id_on_tie", postshadow_held_ranking_uses_lower_post_id_on_tie},
            {"weekly_ranking_picks_better_stale", postshadow_held_weekly_ranking_picks_better_stale},
            {"hostile_same_week_steps_bounded", postshadow_held_hostile_same_week_steps_bounded})
