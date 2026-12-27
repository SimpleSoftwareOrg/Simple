#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/root/tests/again_bench.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum { WORDS_BYTES = 128, NOTE_RECORDS = 7 };

static const char NEVER[] = "its agent did not start";
static const char FIRST_STEPS[] = "ihrbCpwuhsgAXWHSG";
static const char AGAIN_STEPS[] = "irnbCpwuhsgaDAXWHSG";
static const char PUBLISH_STEPS[] = "SeCwaMhTPfm";

typedef struct agent_end {
    int32_t code;
    int32_t exec_error;
    const char *said;
} agent_end;

static char words_room[WORDS_BYTES];
static run_ledger_row parent;
static run_ledger_row follower;

static const char *with_run(const char *before, uint64_t run_id) {
    core_buf_t text;
    memset(words_room, 0, sizeof words_room);
    (void)core_buf_init(&text, words_room, sizeof words_room - 1u);
    core_buf_put_str(&text, core_str_from_cstr(before));
    core_buf_put_u64(&text, run_id);
    return words_room;
}

static bool first_ready(uint8_t engine) {
    if (!again_bench_open(engine)) return false;
    again_watch_cut();
    if (!again_bench_says("start", AGAIN_ISSUE, "started for issue 576") || !again_bench_waited()) return false;
    parent = *again_bench_row(0);
    return parent.phase == RUN_PHASE_READY && parent.parent == 0u;
}

static bool continued(void) {
    again_watch_cut();
    again_bench_newer(true, false);
    if (!again_bench_says("again", parent.run_id, "started for issue 576")) return false;
    follower = *again_bench_row(0);
    return follower.parent == parent.run_id && follower.run_id != parent.run_id;
}

static bool parent_waits(void) {
    const char *want = with_run("busy: run ", follower.run_id);
    if (!again_bench_refuses("publish", parent.run_id, want) || !again_bench_until('A')) return false;
    return again_bench_refuses("publish", parent.run_id, want);
}

static bool repaired(void) {
    if (!again_bench_waited()) return false;
    follower = *again_bench_row(follower.run_id);
    return follower.phase == RUN_PHASE_READY && memcmp(follower.patch, parent.patch, sizeof parent.patch) != 0;
}

static bool names(char letter, const char *want) {
    return strstr(again_watch_words(letter), want) != NULL;
}

static void check_follow_up(ctest_t *test, uint8_t engine) {
    CHECK(test, first_ready(engine));
    CHECK_EQ_STR(test, again_watch_steps(), FIRST_STEPS);
    CHECK(test, continued());
    CHECK(test, parent_waits());
    CHECK(test, repaired());
    CHECK_EQ_STR(test, again_watch_steps(), AGAIN_STEPS);
    CHECK(test, names('w', "0123456789abcdef0123456789abcdef01234567"));
    CHECK(test, names('a', again_bench_hash(parent.patch)));
}

static bool published_in_order(void) {
    const char *steps = again_watch_steps();
    if (strncmp(steps, PUBLISH_STEPS, sizeof PUBLISH_STEPS - 1u) != 0) return false;
    steps += sizeof PUBLISH_STEPS - 1u;
    return steps[strspn(steps, "c")] == '\0';
}

static void check_publish(ctest_t *test, uint64_t run_id, bool newer) {
    again_watch_cut();
    again_bench_newer(true, newer);
    CHECK(test, again_bench_says("publish", run_id, "publishing"));
    CHECK(test, again_bench_waited());
    CHECK(test, published_in_order());
    CHECK_EQ_U64(test, again_bench_row(run_id)->phase, RUN_PHASE_PUBLISHED);
}

static bool not_offered(const agent_end *end) {
    again_bench_agent(end->code, end->exec_error);
    if (!continued() || !again_bench_waited()) return false;
    follower = *again_bench_row(follower.run_id);
    if (follower.phase != RUN_PHASE_READY || follower.verdict != RUN_PATCH_GOOD) return false;
    return again_bench_refuses("publish", follower.run_id, end->said);
}

static void check_never_started(ctest_t *test, uint8_t engine) {
    static const agent_end ends[] = {{.exec_error = ENOENT, .said = NEVER}, {.code = 125, .said = "its agent was cut off"},
                                     {.code = 69, .said = NEVER}, {.code = 75, .said = NEVER}};
    for (size_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        CHECK(test, first_ready(engine));
        CHECK(test, not_offered(&ends[index]));
        CHECK(test, again_bench_close());
    }
}

static void t_a_never_started_note_with_opencode_is_not_published(ctest_t *test) {
    check_never_started(test, AGAIN_OPENCODE);
}

static void t_a_never_started_note_with_agy_is_not_published(ctest_t *test) {
    check_never_started(test, AGAIN_AGY);
}

static bool said_unchanged(void) {
    if (!continued()) return false;
    again_bench_newer(false, false);
    if (!again_bench_waited()) return false;
    return again_bench_says("run", follower.run_id, with_run("No change against run ", parent.run_id));
}

static void t_a_note_that_changed_nothing_is_said_to_have(ctest_t *test) {
    CHECK(test, first_ready(AGAIN_OPENCODE));
    CHECK(test, said_unchanged());
    CHECK(test, again_bench_close());
}

static void t_a_follow_up_with_opencode_goes_the_whole_way(ctest_t *test) {
    check_follow_up(test, AGAIN_OPENCODE);
    check_publish(test, follower.run_id, true);
    CHECK(test, names('P', with_run("HEAD:refs/heads/agent/576-", follower.run_id)));
    CHECK(test, again_bench_refuses("publish", parent.run_id, "which went on from it, is published"));
    CHECK(test, again_bench_close());
}

static void t_a_follow_up_with_agy_goes_the_whole_way(ctest_t *test) {
    check_follow_up(test, AGAIN_AGY);
    check_publish(test, follower.run_id, true);
    CHECK(test, names('P', with_run("HEAD:refs/heads/agent/576-", follower.run_id)));
    CHECK(test, again_bench_refuses("publish", parent.run_id, "which went on from it, is published"));
    CHECK(test, again_bench_close());
}

static bool published_among_questions(void) {
    const char *want = PUBLISH_STEPS;
    for (const char *step = again_watch_steps(); *step != '\0'; step++) {
        if (*step == 'c') continue;
        if (*step != *want) return false;
        want++;
    }
    return *want == '\0';
}

static void t_a_published_run_goes_on_while_its_pull_request_is_open(ctest_t *test) {
    CHECK(test, first_ready(AGAIN_OPENCODE));
    check_publish(test, parent.run_id, false);
    CHECK_EQ_U64(test, again_bench_row(parent.run_id)->pull_state, RUN_PULL_OPEN);
    CHECK(test, continued() && repaired());
    CHECK(test, names('a', again_bench_hash(parent.patch)));
    again_watch_cut();
    again_bench_newer(true, true);
    CHECK(test, again_bench_says("publish", follower.run_id, "publishing") && again_bench_waited());
    CHECK(test, published_among_questions());
    CHECK_EQ_U64(test, again_bench_row(follower.run_id)->phase, RUN_PHASE_PUBLISHED);
    CHECK(test, names('P', with_run("HEAD:refs/heads/agent/576-", follower.run_id)));
    CHECK(test, again_bench_close());
}

static void check_note(ctest_t *test, uint8_t engine) {
    char blob[AGAIN_NAME_BYTES] = "";
    check_follow_up(test, engine);
    CHECK_EQ_U64(test, again_bench_blobs(again_bench_secret, blob), 1u);
    CHECK(test, names('b', blob));
    check_publish(test, follower.run_id, true);
    CHECK_EQ_U64(test, again_watch_leaks(), 0u);
    CHECK_EQ_U64(test, again_bench_lines(), 0u);
    CHECK_EQ_U64(test, again_bench_blobs(again_bench_secret, blob), 1u);
    CHECK(test, again_bench_close());
    CHECK_EQ_U64(test, again_bench_records(RUN_FOLLOWS), 1u);
    CHECK_EQ_U64(test, again_bench_records(RUN_AGAIN_ASKED), 1u);
    CHECK_EQ_U64(test, again_bench_records(RUN_IO_BLOB_PART), 1u);
    CHECK_EQ_U64(test, again_bench_records(0), NOTE_RECORDS);
}

static void t_the_note_with_opencode_is_only_in_the_brief(ctest_t *test) {
    check_note(test, AGAIN_OPENCODE);
}

static void t_the_note_with_agy_is_only_in_the_brief(ctest_t *test) {
    check_note(test, AGAIN_AGY);
}

static void check_report(ctest_t *test, uint8_t engine) {
    char blob[AGAIN_NAME_BYTES] = "";
    CHECK(test, first_ready(engine));
    again_bench_report();
    CHECK(test, continued() && repaired());
    CHECK_EQ_U64(test, follower.has_report, 1u);
    CHECK_EQ_U64(test, again_bench_blobs(again_bench_secret, blob), 2u);
    CHECK(test, again_bench_shows("said", follower.run_id));
    CHECK(test, again_bench_says("run", follower.run_id, "possible now: publish"));
    check_publish(test, follower.run_id, true);
    CHECK_EQ_U64(test, again_watch_leaks(), 0u);
    CHECK_EQ_U64(test, again_bench_lines(), 0u);
    CHECK(test, again_bench_close());
}

static void t_a_report_that_repeats_the_note_is_shown_with_opencode(ctest_t *test) {
    check_report(test, AGAIN_OPENCODE);
}

static void t_a_report_that_repeats_the_note_is_shown_with_agy(ctest_t *test) {
    check_report(test, AGAIN_AGY);
}

CTEST_SUITE("factory_again",
            {"a_note_that_changed_nothing_is_said_to_have", t_a_note_that_changed_nothing_is_said_to_have},
            {"a_never_started_note_with_opencode_is_not_published",
             t_a_never_started_note_with_opencode_is_not_published},
            {"a_never_started_note_with_agy_is_not_published",
             t_a_never_started_note_with_agy_is_not_published},
            {"a_follow_up_with_opencode_goes_the_whole_way", t_a_follow_up_with_opencode_goes_the_whole_way},
            {"a_follow_up_with_agy_goes_the_whole_way", t_a_follow_up_with_agy_goes_the_whole_way},
            {"a_published_run_goes_on_while_its_pull_request_is_open", t_a_published_run_goes_on_while_its_pull_request_is_open},
            {"the_note_with_opencode_is_only_in_the_brief", t_the_note_with_opencode_is_only_in_the_brief},
            {"the_note_with_agy_is_only_in_the_brief", t_the_note_with_agy_is_only_in_the_brief},
            {"a_report_that_repeats_the_note_is_shown_with_opencode", t_a_report_that_repeats_the_note_is_shown_with_opencode},
            {"a_report_that_repeats_the_note_is_shown_with_agy", t_a_report_that_repeats_the_note_is_shown_with_agy})
