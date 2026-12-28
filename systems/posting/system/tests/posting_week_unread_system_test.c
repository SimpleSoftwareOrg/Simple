#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    UNREAD_COMPOSE = 22,
    UNREAD_MONDAY = APPROVAL_KIT_START,
    UNREAD_LATER = APPROVAL_KIT_START + 3600,
    UNREAD_PUBLISHED = 1,
    UNREAD_HEX = 2 * EDITORIAL_ID_BYTES + 1
};

static char unread_hex[3][UNREAD_HEX];

static void unread_hex_of(const uint8_t post_id[EDITORIAL_ID_BYTES], char out[UNREAD_HEX]) {
    for (uint32_t which = 0; which < EDITORIAL_ID_BYTES; which++) (void)snprintf(out + 2u * which, 3u, "%02x", post_id[which]);
}

static void unread_compose(ctest_t *test, uint32_t number) {
    static char args[256];
    char hex[UNREAD_HEX];
    const posts_state *posts = posting_bench_posts(approval_kit_bench());
    (void)snprintf(args, sizeof args, "{\"key\":\"unread%u\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,"
                   "\"text\":\"Week %u\"}", number, (long long)UNREAD_MONDAY, number);
    CHECK(test, approval_kit_tool(test, UNREAD_COMPOSE, args));
    for (uint32_t index = 0; index < posts->count; index++) {
        if (!posting_approval_has_no_event(posts->entries[index].event_id)) continue;
        unread_hex_of(posts->entries[index].post_id, hex);
        if (strcmp(hex, unread_hex[0]) != 0 && strcmp(hex, unread_hex[1]) != 0) (void)snprintf(unread_hex[number], UNREAD_HEX, "%s", hex);
    }
}

static bool unread_tool(ctest_t *test, uint16_t tool, uint32_t number, const char *more) {
    static char args[512];
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"%s}", unread_hex[number], more);
    return approval_kit_tool(test, tool, args);
}

static void unread_approve(ctest_t *test, uint32_t number) {
    static const char label[] = "content_hash: ";
    static char more[96];
    const char *found;
    CHECK(test, unread_tool(test, POSTING_TOOL_SHOW, number, ""));
    found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", found + strlen(label));
    CHECK(test, unread_tool(test, POSTING_TOOL_APPROVE, number, more));
}

static void unread_open(ctest_t *test) {
    memset(unread_hex, 0, sizeof unread_hex);
    approval_kit_open(test, 1u, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
}

static const char *unread_line(const char *needle) {
    static char line[2048];
    for (const char *start = approval_kit_reply(); *start != '\0'; start += strcspn(start, "\n"), start += *start == '\n' ? 1 : 0) {
        (void)snprintf(line, sizeof line, "%.*s", (int)strcspn(start, "\n"), start);
        const bool is_kind = strncmp(needle, "kind=", 5u) == 0;
        if (strstr(line, needle) != NULL && (is_kind || strstr(line, "kind=week_changed") != NULL)) return line;
    }
    return NULL;
}

static const char *unread_alert(ctest_t *test, const char *needle) {
    static char args[32];
    for (uint32_t offset = 0u; offset < 40u; offset += 10u) {
        (void)snprintf(args, sizeof args, "{\"offset\":%u}", offset);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, args));
        const char *found = unread_line(needle);
        if (found != NULL) return found;
    }
    return "";
}

static bool unread_names_the_post(const char *row) {
    static char wanted[96];
    for (uint32_t number = 0u; number < 2u; number++) {
        (void)snprintf(wanted, sizeof wanted, " action=show post_id=%s", unread_hex[number]);
        if (strstr(row, wanted) != NULL) return true;
    }
    return false;
}

static void unread_overview(ctest_t *test, const char *label) {
    static char row[512];
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    const char *found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    (void)snprintf(row, sizeof row, "%.*s", (int)strcspn(found, "\n"), found);
    CHECK(test, unread_names_the_post(row));
    CHECK(test, strstr(row, "_set") == NULL);
}

static void unread_enable(ctest_t *test, uint8_t enabled) {
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_set) + 4u];
    const editorial_channel_set item = {.channel = 1u, .mode = EDITORIAL_MODE_API, .enabled = enabled, .lang_count = 1u, .name_bytes = 4u};
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, sizeof room), EVSTEP_DONE);
}

static void unread_week(ctest_t *test, uint8_t is_batched) {
    const editorial_rule_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    const editorial_rule_week_batch rule = {.channel = 1, .enabled = 1};
    unread_open(test);
    if (is_batched != 0u) {
        CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVSTEP_DONE);
        CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule), EVSTEP_DONE);
    }
    unread_compose(test, 0u);
    unread_compose(test, 1u);
    unread_compose(test, 2u);
    unread_approve(test, 0u);
    unread_approve(test, 1u);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), 1u, 0u), EVSTEP_DONE);
    approval_kit_other_brand_event(test, UNREAD_LATER, UNREAD_PUBLISHED);
}

static void t_an_approved_post_that_waits_for_its_week_is_unread(ctest_t *test) {
    static char wanted[96];
    unread_week(test, 1u);
    (void)snprintf(wanted, sizeof wanted, "post %s", unread_hex[0]);
    const char *row = unread_alert(test, unread_hex[1]);
    CHECK(test, strstr(row, "has to be read before it does") != NULL && strstr(row, wanted) != NULL);
    CHECK(test, strstr(row, "switch_set") == NULL);
}

static void t_an_approved_post_nothing_plans_is_not_waited_for(ctest_t *test) {
    unread_week(test, 0u);
    const char *row = unread_alert(test, unread_hex[1]);
    CHECK(test, strstr(row, "; at the end switch publishing on with switch_set") != NULL);
    CHECK(test, strstr(row, "has to be read before") == NULL);
}

static void unread_stop(ctest_t *test) {
    unread_open(test);
    unread_compose(test, 0u);
    unread_approve(test, 0u);
    CHECK(test, unread_tool(test, POSTING_TOOL_SCHEDULE, 0u, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}");
}

static void t_a_stopped_channel_asks_to_read_before_it_is_switched_on(ctest_t *test) {
    unread_stop(test);
    CHECK(test, strstr(unread_alert(test, "kind=channel_halted"), ", then switch the channel on again") != NULL);
    CHECK(test, strstr(unread_alert(test, "kind=channel_halted"), "first read post") == NULL);
    unread_compose(test, 1u);
    unread_approve(test, 1u);
    CHECK(test, unread_tool(test, POSTING_TOOL_SCHEDULE, 1u, ",\"at\":\"2027-01-16 10:00\""));
    approval_kit_other_brand_event(test, UNREAD_LATER, UNREAD_PUBLISHED);
    const char *row = unread_alert(test, "kind=channel_halted");
    const char *read = strstr(row, ", then first read post ");
    CHECK(test, strstr(row, " (and 1 more) with show") != NULL);
    const char *again = strstr(row, "; then switch the channel on again");
    CHECK(test, read != NULL && again != NULL && read < again);
    CHECK(test, unread_names_the_post(row) && strstr(row, "action=switch_set") == NULL);
    unread_overview(test, "channels_halted count=1");
}

static void unread_correct(ctest_t *test) {
    unread_open(test);
    unread_compose(test, 0u);
    unread_approve(test, 0u);
    CHECK(test, unread_tool(test, POSTING_TOOL_SCHEDULE, 0u, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"ok\":true,\"result\":{\"message_id\":42}}");
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), 1u, 0u), EVSTEP_DONE);
    CHECK(test, unread_tool(test, POSTING_TOOL_EDIT, 0u, ",\"text\":\"Week 0 corrected\""));
    unread_approve(test, 0u);
    approval_kit_other_brand_event(test, UNREAD_LATER, UNREAD_PUBLISHED);
}

static void t_the_overview_names_the_post_before_the_switch(ctest_t *test) {
    unread_correct(test);
    unread_overview(test, "posts_stopped count=1");
    unread_enable(test, 0u);
    unread_overview(test, "channels_disabled count=1");
}

static void t_a_correction_that_waits_is_edited_and_approved(ctest_t *test) {
    static const char STEP[] = "if its text is now wrong, call edit, then approve; then switch publishing on with switch_set";
    unread_correct(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says(STEP));
    CHECK(test, !approval_kit_says("call withdraw, then edit, approve and schedule"));
}

CTEST_SUITE("posting_week_unread_system",
            {"the_overview_names_the_post_before_the_switch", t_the_overview_names_the_post_before_the_switch},
            {"a_correction_that_waits_is_edited_and_approved", t_a_correction_that_waits_is_edited_and_approved},
            {"an_approved_post_that_waits_for_its_week_is_unread", t_an_approved_post_that_waits_for_its_week_is_unread},
            {"an_approved_post_nothing_plans_is_not_waited_for", t_an_approved_post_nothing_plans_is_not_waited_for},
            {"a_stopped_channel_asks_to_read_before_it_is_switched_on", t_a_stopped_channel_asks_to_read_before_it_is_switched_on})
