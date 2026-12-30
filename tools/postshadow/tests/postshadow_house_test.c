#include "ctest/ctest.h"
#include "tools/postshadow/postshadow_house.h"
#include "tools/postshadow/tests/postshadow_test_kit.h"

static const char PLANNED[] = "telegram\t-\t2027-01-15T10:00:00Z\ten\tAmber Beats week round-up\t\n";

static postshadow_kit_lines house_out;
static postshadow_kit_lines house_err;

static postshadow_status postshadow_house_run(const evreplay_config *house) {
    postshadow_options options;
    postshadow_run_args args = {.log_source = postshadow_kit_log_source(),
                                .export_data = (const unsigned char *)PLANNED,
                                .export_size = sizeof PLANNED - 1u,
                                .options = &options,
                                .out_sink = postshadow_kit_lines_sink(&house_out),
                                .err_sink = postshadow_kit_lines_sink(&house_err)};
    postshadow_default_options(&options);
    postshadow_kit_lines_clear(&house_out);
    postshadow_kit_lines_clear(&house_err);
    args.log_source.house = house;
    return postshadow_run_memory(&args, postshadow_kit_work());
}

static void postshadow_house_reads_a_log_of_the_whole_application(ctest_t *test) {
    const evreplay_config house = postshadow_house();
    const posting_zone_setting zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    const postshadow_kit_weekly weekly = {.event_tag = 1u, .channel = 1u, .lang = {'e', 'n'}, .text = "Amber Beats week round-up",
                                          .schedule = true, .due_utc = 1800007200};
    CHECK(test, postshadow_kit_open_house(&house));
    CHECK(test, postshadow_kit_set_zone(&zone));
    CHECK(test, postshadow_kit_add_weekly_draft(&weekly));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_house_run(&house), POSTSHADOW_OK);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.match, 1u);
    CHECK_EQ_I64(test, postshadow_house_run(NULL), POSTSHADOW_ERR_LOG);
    CHECK(test, postshadow_kit_lines_contain(&house_err, "it was written by another build"));
}

CTEST_SUITE("postshadow_house",
            {"reads_a_log_of_the_whole_application", postshadow_house_reads_a_log_of_the_whole_application})
