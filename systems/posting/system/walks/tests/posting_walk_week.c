#include <stdio.h>
#include <string.h>

#include "rt/require.h"
#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/walks/tests/posting_walk_kit.h"

enum { WEEK_LEAD_S = 1800, WEEK_HOUR = 11, WEEK_POSTS_A_DAY = 4, WEEK_NEIGHBOUR = APPROVAL_KIT_EVENT + 1 };

static bool week_step(ctest_t *test, uint16_t kind, const void *fact, uint32_t bytes) {
    const evstep_rc result = posting_bench_step(approval_kit_bench(), kind, fact, bytes);
    posting_kit_i64(test, result, EVSTEP_DONE, __LINE__);
    return result == EVSTEP_DONE;
}

void walk_week_rules(ctest_t *test, uint8_t channel) {
    const editorial_rule_cadence_set rhythm = {.lead_s = WEEK_LEAD_S, .max_per_day = WEEK_POSTS_A_DAY, .channel = channel, .pref_hour = WEEK_HOUR};
    const editorial_rule_week_batch rule = {.channel = channel, .enabled = 1};
    posting_kit_true(test, week_step(test, EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm), __LINE__);
    posting_kit_true(test, week_step(test, EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule), __LINE__);
}

void walk_open_the_week(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    walk_week_rules(test, walk_now()->channel);
    walk_draft_without_event(test, walk_now()->channel, WEEK_NEIGHBOUR, WALK_NEIGHBOUR_TEXT);
    posting_bench_id(post_id, 0x10u, WEEK_NEIGHBOUR);
    walk_hex(post_id, walk_now()->neighbour);
}

static posting_bench_call week_call(void) {
    return (posting_bench_call){.num = WEEK_NEIGHBOUR, .rev = 1, .person = APPROVAL_KIT_PERSON, .actor = EDITORIAL_ORIGIN_PERSON,
                                .text = "not this week"};
}

bool walk_neighbour_approved(ctest_t *test) {
    const posting_bench_call call = week_call();
    walk_world *world = walk_now();
    if (!walk_is_in_a_week() || world->neighbour_state != WALK_NEIGHBOUR_WAITS) return false;
    posting_kit_i64(test, posting_bench_approve(approval_kit_bench(), &call), EVSTEP_DONE, __LINE__);
    world->neighbour_state = WALK_NEIGHBOUR_APPROVED;
    return true;
}

bool walk_neighbour_withdrawn(ctest_t *test) {
    char args[WALK_HEX + 32];
    walk_world *world = walk_now();
    if (!walk_is_in_a_week() || world->neighbour_state != WALK_NEIGHBOUR_WAITS) return false;
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", world->neighbour);
    if (!approval_kit_tool(test, POSTING_TOOL_WITHDRAW, args)) return false;
    world->neighbour_state = WALK_NEIGHBOUR_WITHDRAWN;
    return true;
}

static int64_t week_latest(void) {
    const int64_t start_utc = walk_now()->start_utc;
    return (start_utc > APPROVAL_KIT_START ? start_utc : APPROVAL_KIT_START) - WEEK_LEAD_S;
}

static int64_t walk_week_left(void) {
    if (walk_now()->kind == WALK_FOR_LATER) return POSTING_BENCH_START_UTC + WALK_LATER_S - walk_clock();
    return walk_is_in_a_week() ? week_latest() + 1 - walk_clock() : 0;
}

void walk_wait_out_the_week(void) {
    const int64_t left = walk_week_left();
    if (left > 0) walk_pass(posting_kit_seconds(left));
}

bool walk_week_goes_out(ctest_t *test) {
    (void)test;
    if (walk_week_left() <= 0) return false;
    walk_wait_out_the_week();
    return true;
}

bool walk_names_the_neighbour(const char *words) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    char pub[WALK_HEX];
    if (!walk_is_in_a_week()) return false;
    e2e_pub_id_of(WEEK_NEIGHBOUR, 1, walk_now()->channel, pub_id);
    walk_hex(pub_id, pub);
    return strstr(words, walk_now()->neighbour) != NULL || strstr(words, pub) != NULL;
}

bool walk_is_the_neighbour(const char *words) {
    char own[WALK_HEX];
    walk_name_post(own);
    return walk_names_the_neighbour(words) && strstr(words, own) == NULL;
}

bool walk_asks_for_the_neighbour(const char *row) {
    char words[WALK_HEX + 32];
    if (!walk_is_in_a_week()) return false;
    (void)snprintf(words, sizeof words, "action=approve post_id=%s", walk_now()->neighbour);
    return strstr(row, words) != NULL;
}

bool walk_edit_neighbour(ctest_t *test, const char *row) {
    char words[WALK_HEX + 32];
    char args[WALK_HEX + 64];
    if (!walk_is_in_a_week()) return false;
    (void)snprintf(words, sizeof words, "action=edit post_id=%s", walk_now()->neighbour);
    if (strstr(row, words) == NULL) return false;
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"text\":\"Ok 1\"}", walk_now()->neighbour);
    return approval_kit_tool(test, POSTING_TOOL_EDIT, args);
}

void walk_neighbour_sent(void) {
    walk_world *world = walk_now();
    if (world->neighbour_state != WALK_NEIGHBOUR_APPROVED) walk_note(WALK_RULE_SHOWN, "the week's other post goes out unapproved", "");
    if (world->neighbour_sent != 0) walk_note(WALK_RULE_SECOND_SEND, "the week's other post goes out twice", "");
    world->neighbour_sent = 1;
    world->neighbour_calls = 1;
}

void walk_answer_neighbour(void) {
    static const char body[] = "{\"ok\":true,\"result\":{\"message_id\":900,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
    const e2e_answer_spec spec = {.status = 200, .exchanged = 1, .body = body};
    if (walk_now()->neighbour_calls == 0) return;
    walk_now()->neighbour_calls = 0;
    rigor_require(e2e_answer_latest_go(approval_kit_bench(), &spec) == EVSTEP_DONE);
    walk_read_log();
    e2e_drain_editorial(approval_kit_bench(), 3);
    walk_read_log();
}

bool walk_week_is_due(void) {
    return walk_clock() > week_latest();
}

int64_t walk_goes_out_at(void) {
    if (walk_now()->planned_utc != 0) return walk_now()->planned_utc;
    return walk_is_in_a_week() && !walk_waits_for_approval() ? week_latest() : 0;
}

bool walk_week_is_left_behind(void) {
    const walk_world *world = walk_now();
    return walk_is_in_a_week() && world->neighbour_state == WALK_NEIGHBOUR_APPROVED && world->neighbour_sent == 0 && walk_week_is_due();
}
