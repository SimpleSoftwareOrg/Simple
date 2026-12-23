#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum { NOTICES_TOOL_RULE = 18, NOTICES_TOOL_ALERTS = 19, NOTICES_TICK_S = 600, NOTICES_TICKS = 432, NOTICES_WORDS = 256 };

static const char NOTICES_OWNER[] = "owner@venue-example.test";

static void notices_people(ctest_t *test, uint16_t kind, const void *head, uint32_t bytes) {
    static unsigned char room[256];
    size_t name = kind == POSTING_FOREIGN_PEOPLE_ADDED ? 8u : 0u;
    memcpy(room, head, bytes);
    memcpy(room + bytes, "Invented", name);
    memcpy(room + bytes + name, NOTICES_OWNER, sizeof NOTICES_OWNER - 1u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), kind, room, (uint32_t)(bytes + name + sizeof NOTICES_OWNER - 1u)),
                 EVSTEP_DONE);
}

static void notices_open(ctest_t *test) {
    const people_added person = {.person = APPROVAL_KIT_PERSON, .name_bytes = 8u, .email_bytes = sizeof NOTICES_OWNER - 1u};
    const people_owners_seeded seed = {.count = 1u, .email_1_bytes = sizeof NOTICES_OWNER - 1u};
    approval_kit_open(test, 1, 0);
    notices_people(test, POSTING_FOREIGN_PEOPLE_ADDED, &person, sizeof person);
    notices_people(test, POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, &seed, sizeof seed);
    approval_kit_draft(test, 1);
}

static void notices_switch_on(void) {
    const editorial_notices_set set = {.person = APPROVAL_KIT_PERSON, .daily_min = 600u, .enabled = 1u};
    const ev_head head = {.len = sizeof set, .kind = EDITORIAL_NOTICES_SET, .seq = approval_kit_bench()->next_seq};
    evstep_fold(&approval_kit_bench()->plan, 0, &head, (const unsigned char *)&set);
}

static uint32_t notices_written(ctest_t *test, char *text, size_t cap) {
    uint32_t written = 0u;
    for (uint32_t tick = 0; tick < NOTICES_TICKS; tick++) {
        const posting_bench_record *record;
        CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), NOTICES_TICK_S), EVSTEP_DONE);
        record = posting_bench_first_kind(approval_kit_bench(), EDITORIAL_NOTICE_WANTED);
        if (record == NULL) continue;
        written += 1u;
        (void)snprintf(text, cap, "%.*s", (int)(record->head.len - EDITORIAL_NOTICE_WANTED_BYTES),
                       (const char *)record->payload + EDITORIAL_NOTICE_WANTED_BYTES);
    }
    return written;
}

static void t_notices_give_the_step_the_alerts_give(ctest_t *test) {
    char step[NOTICES_WORDS] = {0};
    const char *start;
    notices_open(test);
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_ALERTS, "{}"));
    start = strstr(approval_kit_reply(), " action=");
    CHECK(test, start != NULL);
    if (start == NULL) return;
    (void)snprintf(step, sizeof step, "%.*s", (int)strcspn(start + 8, " \n"), start + 8);
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_RULE, "{\"kind\":\"notices\"}"));
    CHECK(test, approval_kit_says("Messages about alerts are off"));
    CHECK(test, approval_kit_says("The next message would say:\n"));
    CHECK(test, approval_kit_says(step));
}

static void t_notices_write_nothing_while_off(ctest_t *test) {
    char text[NOTICES_WORDS] = {0};
    notices_open(test);
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_RULE, "{\"kind\":\"notices\",\"daily\":\"12:00\"}"));
    CHECK(test, approval_kit_says("Daily message at 12:00."));
    CHECK_EQ_U64(test, notices_written(test, text, sizeof text), 0u);
}

static void t_notices_write_one_message_for_one_draft(ctest_t *test) {
    char text[NOTICES_WORDS] = {0};
    notices_open(test);
    notices_switch_on();
    CHECK_EQ_U64(test, notices_written(test, text, sizeof text), 1u);
    CHECK(test, strstr(text, "Open in all: 1.") != NULL);
}

static void t_notices_keep_their_times_over_a_restart(ctest_t *test) {
    notices_open(test);
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_RULE, "{\"kind\":\"notices\",\"daily\":\"12:15\"}"));
    approval_kit_restart(test);
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_RULE, "{\"kind\":\"notices\"}"));
    CHECK(test, approval_kit_says("Daily message at 12:15."));
}

CTEST_SUITE("posting_notices_system",
            {"give_the_step_the_alerts_give", t_notices_give_the_step_the_alerts_give},
            {"write_nothing_while_off", t_notices_write_nothing_while_off},
            {"write_one_message_for_one_draft", t_notices_write_one_message_for_one_draft},
            {"keep_their_times_over_a_restart", t_notices_keep_their_times_over_a_restart})
