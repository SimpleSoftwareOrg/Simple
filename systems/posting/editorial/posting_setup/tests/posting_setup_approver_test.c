#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_setup/tests/posting_setup_bench.h"

enum { LEFT_PERSON = 7, LEFT_REVISION = 2, LEFT_EDITORS_TOOL = 16, LEFT_APPROVERS_TOOL = 17 };

static const char LEFT_LEAD[] =
    "The approvals of this person stay valid, so these posts still go out. Withdraw a post that should not go out:\n";
static const char LEFT_LINE[] = "- action=withdraw post_id=01000000000000000000000000000000 channel=1 title=(written by a person)\n";
static const char LEFT_APPROVER_GOES[] = "{\"person\":7,\"enabled\":false}";

static posting_setup_bench left_bench;

static void left_open(ctest_t *test) {
    const char *owners[1] = {"owner@venue-example.test"};
    const editorial_posting_approver_set right = {.person = LEFT_PERSON, .enabled = 1};
    const editorial_posting_editor_set role = {.person = LEFT_PERSON, .role = POSTING_ROLE_EDITOR};
    const ev_head head = {.seq = 1};
    CHECK(test, posting_setup_bench_open(&left_bench));
    CHECK_EQ_I64(test, posting_setup_bench_add_person(&left_bench, 1u, "Owner", owners[0]), EVTEST_OK);
    CHECK_EQ_I64(test, posting_setup_bench_seed_owners(&left_bench, owners, 1u, 100), EVTEST_OK);
    posting_ask_access_on_approver_set(posting_setup_bench_access(), &head, &right);
    posting_ask_access_on_editor_set(posting_setup_bench_access(), &head, &role);
    posting_setup_bench_posts()->entries[0] = (posts_entry){
        .post_id = {1}, .revision = LEFT_REVISION, .state = EDITORIAL_POST_APPROVED_STATE, .channel = 1, .origin = EDITORIAL_ORIGIN_PERSON,
        .approver = LEFT_PERSON};
    posting_setup_bench_posts()->count = 1;
}

static void left_ask(ctest_t *test, uint16_t tool, const char *args) {
    const posting_setup_bench_call call = {.tool = tool, .caller = 1u, .person = 1u, .args = args};
    CHECK_EQ_I64(test, posting_setup_bench_ask(&left_bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, left_bench.reply_error, 0);
}

static bool left_names_it(void) {
    return strstr(left_bench.reply_text, LEFT_LEAD) != NULL && strstr(left_bench.reply_text, LEFT_LINE) != NULL;
}

static void left_check(ctest_t *test, bool is_named) {
    left_ask(test, LEFT_APPROVERS_TOOL, LEFT_APPROVER_GOES);
    CHECK(test, is_named ? left_names_it() : strcmp(left_bench.reply_text, "Updated approver right.\n") == 0);
    left_open(test);
}

static void t_a_lost_right_names_what_still_goes_out(ctest_t *test) {
    left_open(test);
    left_check(test, true);
    left_ask(test, LEFT_APPROVERS_TOOL, "{\"person\":7,\"enabled\":true}");
    CHECK(test, strcmp(left_bench.reply_text, "Updated approver right.\n") == 0);
    left_ask(test, LEFT_APPROVERS_TOOL, "{\"person\":8,\"enabled\":false}");
    CHECK(test, strcmp(left_bench.reply_text, "Updated approver right.\n") == 0);
}

static void t_a_smaller_role_names_it_too(ctest_t *test) {
    char args[48];
    for (int role = POSTING_ROLE_NONE; role <= POSTING_ROLE_EDITOR; role++) {
        left_open(test);
        (void)snprintf(args, sizeof args, "{\"person\":7,\"role\":%d}", role);
        left_ask(test, LEFT_EDITORS_TOOL, args);
        CHECK(test, role < POSTING_ROLE_EDITOR ? left_names_it() : strcmp(left_bench.reply_text, "Updated editor role.\n") == 0);
    }
}

static void t_only_their_approved_posts(ctest_t *test) {
    posts_entry *entry = &posting_setup_bench_posts()->entries[0];
    left_open(test);
    entry->state = EDITORIAL_POST_SCHEDULED_STATE;
    left_check(test, true);
    entry->state = EDITORIAL_POST_DRAFT;
    left_check(test, false);
    entry->state = EDITORIAL_POST_WITHDRAWN_STATE;
    left_check(test, false);
    entry->approver = LEFT_PERSON + 1;
    left_check(test, false);
}

static void t_what_has_left_or_was_missed_is_not_named(ctest_t *test) {
    static const uint8_t STATES[] = {EDITORIAL_PUB_DUE_STATE, EDITORIAL_PUB_IN_FLIGHT_STATE, EDITORIAL_PUB_LIVE_STATE, EDITORIAL_PUB_FAILED_STATE,
                                     EDITORIAL_PUB_UNKNOWN_STATE, EDITORIAL_PUB_WAITS_PERSON_STATE};
    posting_content_pub *pub = &posting_setup_bench_content()->pubs[3];
    schedule_entry *plan = &posting_setup_bench_schedule()->entries[0];
    left_open(test);
    for (size_t index = 0; index < 2 * sizeof STATES; index++) {
        const uint8_t state = STATES[index % sizeof STATES];
        const bool has_left = index >= sizeof STATES;
        *pub = (posting_content_pub){.post_id = {1}, .revision = LEFT_REVISION, .used = 1, .state = state, .sent = {.has_left = has_left ? 1 : 0}};
        left_check(test, state == EDITORIAL_PUB_DUE_STATE || (state == EDITORIAL_PUB_IN_FLIGHT_STATE && !has_left));
    }
    *pub = (posting_content_pub){.post_id = {1}, .revision = LEFT_REVISION - 1, .used = 1, .state = EDITORIAL_PUB_LIVE_STATE};
    left_check(test, true);
    *pub = (posting_content_pub){.post_id = {2}, .revision = LEFT_REVISION, .used = 1, .state = EDITORIAL_PUB_LIVE_STATE};
    left_check(test, true);
    *plan = (schedule_entry){.post_id = {1}, .revision = LEFT_REVISION, .state = EDITORIAL_POST_SCHEDULED_STATE, .missed = 1};
    posting_setup_bench_schedule()->post_count = 1;
    left_check(test, false);
}

CTEST_SUITE("posting_setup_approver", {"a_lost_right_names_what_still_goes_out", t_a_lost_right_names_what_still_goes_out},
            {"a_smaller_role_names_it_too", t_a_smaller_role_names_it_too}, {"only_their_approved_posts", t_only_their_approved_posts},
            {"what_has_left_or_was_missed_is_not_named", t_what_has_left_or_was_missed_is_not_named})
