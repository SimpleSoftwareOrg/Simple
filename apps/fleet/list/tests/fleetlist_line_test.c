#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/fleet/list/fleetlist.h"
#include "ctest/ctest.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "systems/fleet/work/catalog/work_catalog.h"

static char line[FLEETLIST_LINE_BYTES];

static bool print(uint16_t kind, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = 9};
    return fleetlist_line(&head, payload, line);
}

static void t_every_cause_has_its_word(ctest_t *test) {
    static const char *const words[] = {"exit", "wall", "stopped", "memory", "disk", "reboot", "lost"};
    char expected[FLEETLIST_LINE_BYTES];
    for (uint8_t cause = NODEWORK_CAUSE_EXIT; cause <= NODEWORK_CAUSE_LOST; cause++) {
        nodework_ended ended = {.key = {.seq = 4, .cluster = 2, .epoch = 1}, .job = 3, .code = -1, .cause = cause};
        (void)snprintf(expected, sizeof expected, "9 ended 2-1-4 3 %s -1 extra 0000000000000000000000000000000000000000000000000000000000000000\n",
                       words[cause - 1]);
        CHECK(test, print(WORK_ENDED, &ended, sizeof ended));
        CHECK_EQ_STR(test, line, expected);
    }
}

static void t_health_and_class_have_their_words(ctest_t *test) {
    static const char *const health[] = {"9 node 23 healthy\n", "9 node 23 suspect\n", "9 node 23 away\n"};
    nodework_job_wanted wanted = {.wall_limit_ms = 1, .work_class = NODEWORK_EXCLUSIVE};
    for (uint8_t state = NODEWORK_HEALTHY; state <= NODEWORK_AWAY; state++) {
        nodework_node_changed changed = {.node = NODEWORK_NODE_LAST, .health = state};
        CHECK(test, print(WORK_NODE_CHANGED, &changed, sizeof changed));
        CHECK_EQ_STR(test, line, health[state - 1]);
    }
    CHECK(test, print(WORK_JOB_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_STR(test, line, "9 job_wanted exclusive 0000000000000000000000000000000000000000000000000000000000000000\n");
}

static void t_a_digest_keeps_its_order(ctest_t *test) {
    nodework_ended ended = {.key = {.seq = 4, .cluster = 1, .epoch = 1}, .job = 3, .cause = NODEWORK_CAUSE_EXIT, .is_result = 1};
    for (uint8_t index = 0; index < NODEWORK_DIGEST_BYTES; index++) ended.result_digest[index] = (uint8_t)(0xE0 + index);
    CHECK(test, print(WORK_ENDED, &ended, sizeof ended));
    CHECK_EQ_STR(test, line, "9 ended 1-1-4 3 exit 0 counts e0e1e2e3e4e5e6e7e8e9eaebecedeeeff0f1f2f3f4f5f6f7f8f9fafbfcfdfeff\n");
}

static void t_the_longest_line_has_room(ctest_t *test) {
    nodework_ended ended = {.key = {.seq = INT64_MAX, .cluster = UINT32_MAX, .epoch = UINT32_MAX}, .job = INT64_MAX,
                            .code = INT32_MIN, .cause = NODEWORK_CAUSE_STOPPED, .is_result = 1};
    ev_head head = {.len = sizeof ended, .kind = WORK_ENDED, .seq = UINT64_MAX};
    CHECK(test, fleetlist_line(&head, (const unsigned char *)&ended, line));
    CHECK_EQ_STR(test, line, "18446744073709551615 ended 4294967295-4294967295-9223372036854775807 9223372036854775807 stopped -2147483648 counts "
                             "0000000000000000000000000000000000000000000000000000000000000000\n");
}

static void t_other_records_are_left_out(ctest_t *test) {
    nodework_look look = {0};
    ev_started started = {.starts = 1};
    CHECK(test, print(WORK_LOOK, &look, sizeof look));
    CHECK_EQ_STR(test, line, "");
    CHECK(test, print(EV_KIND_STARTED, &started, sizeof started));
    CHECK_EQ_STR(test, line, "");
}

static void t_a_record_no_head_writes_is_refused(ctest_t *test) {
    nodework_node_changed changed = {.node = 1, .health = NODEWORK_AWAY};
    CHECK(test, !print(WORK_JOB_DROPPED + 1, &changed, sizeof changed));
    CHECK(test, !print(WORK_NODE_CHANGED, &changed, sizeof changed - 1));
    changed.health = NODEWORK_AWAY + 1;
    CHECK(test, !print(WORK_NODE_CHANGED, &changed, sizeof changed));
    changed.health = NODEWORK_AWAY;
    changed.reserved[0] = 1;
    CHECK(test, !print(WORK_NODE_CHANGED, &changed, sizeof changed));
}

CTEST_SUITE("fleetlist_line",
            {"every_cause_has_its_word", t_every_cause_has_its_word},
            {"health_and_class_have_their_words", t_health_and_class_have_their_words},
            {"a_digest_keeps_its_order", t_a_digest_keeps_its_order},
            {"the_longest_line_has_room", t_the_longest_line_has_room},
            {"other_records_are_left_out", t_other_records_are_left_out},
            {"a_record_no_head_writes_is_refused", t_a_record_no_head_writes_is_refused})
