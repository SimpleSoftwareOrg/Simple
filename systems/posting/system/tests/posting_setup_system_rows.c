#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"

static const char *const EDITORIAL_TOOL_NAMES[24] = {
    "posting_waiting", "posting_show", "posting_edit", "posting_approve", "posting_approve_period", "posting_reject",
    "posting_withdraw", "posting_schedule", "posting_where", "posting_setup_show", "posting_channel_set",
    "posting_channel_desc_set", "posting_route_set", "posting_route_ids_set", "posting_image_base_set",
    "posting_limits_set", "posting_editors_set", "posting_approvers_set", "posting_rule_set", "posting_alerts",
    "posting_waiting_all", "posting_clear", "posting_compose", "posting_resolve"};
static const char *const CHANNELS_TOOL_NAMES[5] = {
    "posting_chan_setup_show", "posting_switch_set", "posting_watch_set", "posting_status", "posting_keys"};
static const char *const ASSIST_TOOL_NAMES[13] = {
    "posting_desk_claim", "posting_desk_report", "posting_desk_renew", "posting_desk_setup_show",
    "posting_desk_caller_set", "posting_desk_site_set", "posting_desk_lease_set", "posting_playbook_set",
    "posting_manual_list", "posting_manual_pack", "posting_manual_posted", "posting_manual_skip", "posting_desk_blob"};

void posting_setup_sys_check_tool_rows(ctest_t *test, const declare_table *editorial, const declare_table *channels, const declare_table *assist) {
    CHECK_EQ_U64(test, editorial->tool_count, 24u);
    CHECK_EQ_U64(test, editorial->action_count, 0u);
    CHECK_EQ_U64(test, editorial->family_count, 0u);
    CHECK_EQ_U64(test, channels->tool_count, 5u);
    CHECK_EQ_U64(test, channels->action_count, 0u);
    CHECK_EQ_U64(test, channels->family_count, 0u);
    CHECK_EQ_U64(test, assist->tool_count, 13u);
    CHECK_EQ_U64(test, assist->action_count, 0u);
    CHECK_EQ_U64(test, assist->family_count, 0u);
    for (uint16_t idx = 0u; idx < 24u; idx++) {
        CHECK_EQ_STR(test, editorial->tools[idx].name, EDITORIAL_TOOL_NAMES[idx]);
    }
    for (uint16_t idx = 0u; idx < 5u; idx++) {
        CHECK_EQ_STR(test, channels->tools[idx].name, CHANNELS_TOOL_NAMES[idx]);
    }
    for (uint16_t idx = 0u; idx < 13u; idx++) {
        CHECK_EQ_STR(test, assist->tools[idx].name, ASSIST_TOOL_NAMES[idx]);
    }
}
