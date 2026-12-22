#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/assist/desk_setup/desk_setup.h"
#include "systems/posting/channels/chan_setup/chan_setup.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"

static const char *const EDITORIAL_FIRST_TOOLS[9] = {
    "posting_waiting", "posting_show", "posting_edit", "posting_approve", "posting_approve_period",
    "posting_reject", "posting_withdraw", "posting_schedule", "posting_where"};

void posting_setup_sys_check_tool_rows(ctest_t *test, const declare_table *editorial, const declare_table *channels, const declare_table *assist) {
    CHECK_EQ_U64(test, editorial->tool_count, 23u);
    CHECK_EQ_U64(test, editorial->action_count, 0u);
    CHECK_EQ_U64(test, editorial->family_count, 0u);
    CHECK_EQ_U64(test, channels->tool_count, 4u);
    CHECK_EQ_U64(test, channels->action_count, 0u);
    CHECK_EQ_U64(test, channels->family_count, 0u);
    CHECK_EQ_U64(test, assist->tool_count, 13u);
    CHECK_EQ_U64(test, assist->action_count, 0u);
    CHECK_EQ_U64(test, assist->family_count, 0u);
    for (uint16_t idx = 0u; idx < 9u; idx++) {
        CHECK_EQ_STR(test, editorial->tools[idx].name, EDITORIAL_FIRST_TOOLS[idx]);
    }
    for (uint16_t idx = 0u; idx < 10u; idx++) {
        CHECK_EQ_STR(test, editorial->tools[9u + idx].name, posting_setup_tool_rows[idx].name);
    }
    CHECK_EQ_STR(test, editorial->tools[19].name, "posting_alerts");
    CHECK_EQ_STR(test, editorial->tools[20].name, "posting_waiting_all");
    CHECK_EQ_STR(test, editorial->tools[21].name, "posting_clear");
    CHECK_EQ_STR(test, editorial->tools[22].name, "posting_compose");
    for (uint16_t idx = 0u; idx < 3u; idx++) {
        CHECK_EQ_STR(test, channels->tools[idx].name, chan_setup_tool_rows[idx].name);
        CHECK_EQ_STR(test, assist->tools[idx].name, assist_desk_tool_rows[idx].name);
    }
    CHECK_EQ_STR(test, channels->tools[3].name, chan_setup_tool_rows[3].name);
    for (uint16_t idx = 0u; idx < 5u; idx++) {
        CHECK_EQ_STR(test, assist->tools[3u + idx].name, desk_setup_tool_rows[idx].name);
    }
}

