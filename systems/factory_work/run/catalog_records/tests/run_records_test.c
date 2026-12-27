#include <stddef.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/catalog_records/catalog_records.h"

static void the_agent_records_keep_their_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(run_agent_tally), 104);
    CHECK_EQ_U64(test, sizeof(run_agent_read), 128);
    CHECK_EQ_U64(test, sizeof(run_agent_word), 8);
    CHECK_EQ_U64(test, sizeof(run_agent_step), 24);
    CHECK_EQ_U64(test, sizeof(run_agent_tool), 64);
    CHECK_EQ_U64(test, sizeof(run_agent_usage), 64);
    CHECK_EQ_U64(test, sizeof(run_agent_ended), 128);
}

static void the_brief_records_keep_their_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(run_brief_wanted), 24);
    CHECK_EQ_U64(test, sizeof(run_brief_based), 48);
    CHECK_EQ_U64(test, sizeof(run_brief_compose), 120);
    CHECK_EQ_U64(test, sizeof(run_brief_ready), 96);
    CHECK_EQ_U64(test, sizeof(run_brief_failed), 24);
    CHECK_EQ_U64(test, sizeof(run_brief_titled), 16);
}

static void the_disk_records_keep_their_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(run_disk_free), 32);
    CHECK_EQ_U64(test, sizeof(run_disk_size), 64);
    CHECK_EQ_U64(test, sizeof(run_disk_same), 8);
    CHECK_EQ_U64(test, sizeof(run_disk_seen), 8);
    CHECK_EQ_U64(test, sizeof(run_disk_watch), 8);
}

static void the_follow_records_keep_their_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(run_again_asked), 56);
    CHECK_EQ_U64(test, sizeof(run_follows), 96);
    CHECK_EQ_U64(test, sizeof(run_clone_check), 48);
}

static void the_limit_records_keep_their_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(run_start_asked), 24);
    CHECK_EQ_U64(test, sizeof(run_limits_set), 16);
    CHECK_EQ_U64(test, sizeof(run_limits_reached), 16);
}

static void the_order_records_keep_their_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(run_asked), 32);
    CHECK_EQ_U64(test, sizeof(run_answered), 24);
    CHECK_EQ_U64(test, sizeof(run_discard_wanted), 8);
    CHECK_EQ_U64(test, sizeof(run_discarded), 16);
    CHECK_EQ_U64(test, sizeof(run_issues_wanted), 8);
    CHECK_EQ_U64(test, sizeof(run_issues_listed), 8);
    CHECK_EQ_U64(test, sizeof(run_issues_failed), 8);
    CHECK_EQ_U64(test, sizeof(run_limit), 8);
}

static void the_result_records_keep_their_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(run_patch_ready), 96);
    CHECK_EQ_U64(test, sizeof(run_patch_failed), 16);
    CHECK_EQ_U64(test, sizeof(run_publish_wanted), 128);
    CHECK_EQ_U64(test, sizeof(run_published), 56);
    CHECK_EQ_U64(test, sizeof(run_publish_failed), 16);
    CHECK_EQ_U64(test, sizeof(run_pull_seen), 24);
    CHECK_EQ_U64(test, sizeof(run_pull_merge), 16);
    CHECK_EQ_U64(test, sizeof(run_report_read), 16);
    CHECK_EQ_U64(test, sizeof(run_patch_check), 80);
    CHECK_EQ_U64(test, sizeof(run_patch_guarded), 32);
    CHECK_EQ_U64(test, sizeof(run_project_issues), 40);
    CHECK_EQ_U64(test, sizeof(run_list_asked), 16);
    CHECK_EQ_U64(test, sizeof(run_list_check), 48);
    CHECK_EQ_U64(test, sizeof(run_guard_check), 48);
    CHECK_EQ_U64(test, sizeof(run_publish_found), 56);
}

static void the_said_records_keep_their_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(run_said_ready), 64);
    CHECK_EQ_U64(test, sizeof(run_said_read), 96);
}

static void the_show_records_keep_their_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(run_show_asked), 16);
    CHECK_EQ_U64(test, sizeof(run_show_read), 64);
    CHECK_EQ_U64(test, sizeof(run_show_part), 96);
}

CTEST_SUITE("run_catalog_records",
            {"the_agent_records_keep_their_sizes", the_agent_records_keep_their_sizes},
            {"the_brief_records_keep_their_sizes", the_brief_records_keep_their_sizes},
            {"the_disk_records_keep_their_sizes", the_disk_records_keep_their_sizes},
            {"the_follow_records_keep_their_sizes", the_follow_records_keep_their_sizes},
            {"the_limit_records_keep_their_sizes", the_limit_records_keep_their_sizes},
            {"the_order_records_keep_their_sizes", the_order_records_keep_their_sizes},
            {"the_result_records_keep_their_sizes", the_result_records_keep_their_sizes},
            {"the_said_records_keep_their_sizes", the_said_records_keep_their_sizes},
            {"the_show_records_keep_their_sizes", the_show_records_keep_their_sizes})
