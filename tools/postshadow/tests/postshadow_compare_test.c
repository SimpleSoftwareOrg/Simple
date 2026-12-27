#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/postshadow/tests/postshadow_test_kit.h"

static postshadow_kit_lines cmp_out;
static postshadow_kit_lines cmp_err;

static unsigned char cmp_exp_bytes[4096];

static postshadow_status postshadow_cmp_run(const char *export_text, const postshadow_options *opts) {
    postshadow_run_args args;
    size_t length = strlen(export_text);
    postshadow_kit_lines_clear(&cmp_out);
    postshadow_kit_lines_clear(&cmp_err);
    if (length > 0) memcpy(cmp_exp_bytes, export_text, length);
    args = (postshadow_run_args){
        .log_source = postshadow_kit_log_source(),
        .export_data = cmp_exp_bytes,
        .export_size = length,
        .options = opts,
        .out_sink = postshadow_kit_lines_sink(&cmp_out),
        .err_sink = postshadow_kit_lines_sink(&cmp_err),
    };
    return postshadow_run_memory(&args, postshadow_kit_work());
}

static void postshadow_cmp_exact_match_returns_ok(ctest_t *test) {
    postshadow_options opts;
    postshadow_kit_draft draft = {.event_tag = 1, .channel = 1, .lang = {'e', 'n'},
                                  .event_start_utc = 1800000000, .text = "Night show",
                                  .images = {"portrait", "square"}, .image_count = 2,
                                  .schedule = true, .due_utc = 1800003600};
    const char *exp = "telegram\t20000000000000000000000000000001\t2027-01-15T09:00:00Z\ten\t"
                      "Night show  \\r\\n\tportrait,square\n";
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_draft(&draft));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_cmp_run(exp, &opts), POSTSHADOW_OK);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.match, 1);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.non_matching, 0);
}

static void postshadow_cmp_tolerance_edge(ctest_t *test) {
    postshadow_options opts;
    postshadow_kit_draft draft = {.event_tag = 1, .channel = 1, .lang = {'e', 'n'},
                                  .event_start_utc = 1800000000, .text = "Line",
                                  .schedule = true, .due_utc = 1800003600};
    const char *exact_edge = "telegram\t20000000000000000000000000000001\t2027-01-15T09:15:00Z\ten\tLine\t\n";
    const char *past_edge = "telegram\t20000000000000000000000000000001\t2027-01-15T09:15:01Z\ten\tLine\t\n";
    const char *wrong_clock = "telegram\t20000000000000000000000000000001\t2027-01-15T08:00:00Z\ten\tLine\t\n";
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_draft(&draft));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_cmp_run(exact_edge, &opts), POSTSHADOW_OK);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.time_differs, 0);
    CHECK_EQ_I64(test, postshadow_cmp_run(past_edge, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.time_differs, 1);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.pairs[0].diff_mask, 2);
    CHECK_EQ_I64(test, postshadow_cmp_run(wrong_clock, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.time_differs, 1);
}

static void postshadow_cmp_images_order_and_names(ctest_t *test) {
    postshadow_options opts;
    postshadow_kit_draft draft = {.event_tag = 1, .channel = 4, .lang = {'e', 'n'},
                                  .event_start_utc = 1800000000, .text = "Card",
                                  .images = {"first", "second"}, .image_count = 2};
    const char *swapped = "facebook\t20000000000000000000000000000001\t2027-01-15T09:00:00Z\ten\tCard\tsecond,first\n";
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_draft(&draft));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_cmp_run(swapped, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.per_channel[3].images_differs, 1);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.pairs[0].diff_mask, POSTSHADOW_DIFF_IMAGES | POSTSHADOW_DIFF_NOT_PLANNED);
}

static void postshadow_cmp_combined_diff_kinds(ctest_t *test) {
    postshadow_options opts;
    postshadow_kit_draft draft = {.event_tag = 2, .channel = 5, .lang = {'b', 'g'},
                                  .event_start_utc = 1800000000, .text = "Draft text",
                                  .images = {"alpha"}, .image_count = 1,
                                  .schedule = true, .due_utc = 1800000000};
    const char *exp = "instagram\t20000000000000000000000000000002\t2027-01-15T11:00:00Z\tbg\tDraft copy\tbeta\n";
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_draft(&draft));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_cmp_run(exp, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.text_differs, 1);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.time_differs, 1);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.images_differs, 1);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.pairs[0].diff_mask, 7);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.pairs[0].text_offset, 6);
}

static void postshadow_cmp_missing_and_extra_range(ctest_t *test) {
    postshadow_options opts;
    postshadow_kit_draft inside = {.event_tag = 2, .channel = 2, .lang = {'e', 'n'},
                                   .event_start_utc = 1800005000, .text = "Inside"};
    postshadow_kit_draft outside = {.event_tag = 3, .channel = 2, .lang = {'e', 'n'},
                                    .event_start_utc = 1800100000, .text = "Outside"};
    const char *exp = "viber\t20000000000000000000000000000001\t2027-01-15T08:00:00Z\ten\tMissing\t\n"
                      "viber\t20000000000000000000000000000009\t2027-01-15T12:00:00Z\ten\tMissing2\t\n";
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_draft(&inside));
    CHECK(test, postshadow_kit_add_draft(&outside));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_cmp_run(exp, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.missing, 2);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.extra, 1);
}

static void postshadow_cmp_newest_revision_and_closed_skipped(ctest_t *test) {
    postshadow_options opts;
    postshadow_kit_draft edited = {.event_tag = 1, .channel = 1, .lang = {'e', 'n'},
                                   .event_start_utc = 1800000000, .text = "Old text",
                                   .edit_count = 1, .edit_text = "New text", .schedule = true, .due_utc = 1800000000};
    postshadow_kit_draft stale = {.event_tag = 2, .channel = 1, .lang = {'e', 'n'},
                                  .event_start_utc = 1800000000, .text = "Stale", .mark_stale = true};
    postshadow_kit_draft gone = {.event_tag = 3, .channel = 1, .lang = {'e', 'n'},
                                 .event_start_utc = 1800000000, .text = "Gone", .withdraw = true};
    const char *exp = "telegram\t20000000000000000000000000000001\t2027-01-15T08:00:00Z\ten\tNew text\t\n";
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_draft(&edited));
    CHECK(test, postshadow_kit_add_draft(&stale));
    CHECK(test, postshadow_kit_add_draft(&gone));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_cmp_run(exp, &opts), POSTSHADOW_OK);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.match, 1);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.extra, 0);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.closed_here, 2);
}

CTEST_SUITE("postshadow_compare",
            {"exact_match_returns_ok", postshadow_cmp_exact_match_returns_ok},
            {"tolerance_edge", postshadow_cmp_tolerance_edge},
            {"images_order_and_names", postshadow_cmp_images_order_and_names},
            {"combined_diff_kinds", postshadow_cmp_combined_diff_kinds},
            {"missing_and_extra_range", postshadow_cmp_missing_and_extra_range},
            {"newest_revision_and_closed_skipped", postshadow_cmp_newest_revision_and_closed_skipped})
