#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_VERDICT_ROUNDS = 5, LOOPWORK_VERDICT_ROUND_MS = 1000, LOOPWORK_VERDICT_TWO = 10 };

static loopwork loopwork_verdict_work;
static loopstage loopwork_verdict_stage;

static const loopbook_ticket *loopwork_verdict_ticket(void) {
    static loopbook_ticket none;
    const loopbook_ticket *ticket = loopbook_find(&loopwork_verdict_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket : &none;
}

static void loopwork_verdict_round(void) {
    loopwork_verdict_stage.now += LOOPWORK_VERDICT_ROUND_MS;
    loopwork_round(&loopwork_verdict_work);
}

static bool loopwork_verdict_begin(int32_t guard_code) {
    loopwork *work = &loopwork_verdict_work;
    loopstage_init(&loopwork_verdict_stage);
    loopwork_verdict_stage.guard_code = guard_code;
    memset(work->wait, 0, sizeof work->wait);
    memset(work->looked_ms, 0, sizeof work->looked_ms);
    if (!loopwork_open(work, &loopwork_verdict_stage.world) || !loopwork_read_settings(work) || !loopwork_read_journal(work, true)) return false;
    for (uint32_t round = 0; round < LOOPWORK_VERDICT_ROUNDS && loopwork_verdict_ticket()->state != LOOPBOOK_READING; round++) loopwork_verdict_round();
    return loopwork_verdict_ticket()->state == LOOPBOOK_READING;
}

static void loopwork_verdict_say(const char *word, const char *reader) {
    char name[PORTS_KFS_NAME_MAX + 1u];
    core_buf_t into;
    (void)core_buf_init(&into, name, sizeof name);
    looptext_put(&into, word);
    core_buf_put_char(&into, '.');
    core_buf_put_str(&into, looptext_cut_bytes(core_str_from_cstr(loopwork_verdict_ticket()->digest), LOOPSTAGE_NAMED));
    core_buf_put_char(&into, '.');
    looptext_put(&into, reader);
    looptext_put(&into, ".json");
    loopstage_answer(&loopwork_verdict_stage, core_buf_cstr(&into), &(loopstage_verdict){loopwork_verdict_ticket()->digest, word, reader});
}

static loopbook_state loopwork_verdict_next(void) {
    loopwork_verdict_round();
    return loopwork_verdict_ticket()->state;
}

static void a_no_stands_whoever_says_yes(ctest_t *test) {
    static const char *const others[] = {"anna", "ben", "a", "zoe-a-name-of-forty-letters-in-all-000000"};
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, loopwork_verdict_begin(0));
        loopwork_verdict_say("no", "ben");
        loopwork_verdict_say("yes", others[index]);
        CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_NO);
        CHECK(test, loopwork_verdict_begin(0));
        loopwork_verdict_say("yes", others[index]);
        loopwork_verdict_say("no", "ben");
        CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_NO);
    }
}

static void two_readers_answer_beside_each_other(ctest_t *test) {
    CHECK(test, loopwork_verdict_begin(LOOPWORK_VERDICT_TWO));
    loopwork_verdict_say("yes", "anna");
    CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_READING);
    loopwork_verdict_say("yes", "anna");
    CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_READING);
    loopwork_verdict_say("yes", "ben");
    CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_YES);
    CHECK(test, loopwork_verdict_begin(LOOPWORK_VERDICT_TWO));
    loopwork_verdict_say("yes", "anna");
    loopwork_verdict_say("no", "ben");
    loopwork_verdict_say("yes", "carla");
    CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_NO);
}

static void a_no_is_found_among_many(ctest_t *test) {
    static const char *const names[] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j"};
    CHECK(test, loopwork_verdict_begin(0));
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) loopwork_verdict_say("yes", names[index]);
    loopwork_verdict_say("no", "zoe");
    CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_NO);
    CHECK(test, loopwork_verdict_begin(0));
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) loopwork_verdict_say("no", names[index]);
    loopwork_verdict_say("yes", "zoe");
    CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_NO);
}

static void an_answer_for_another_digest_is_none(ctest_t *test) {
    CHECK(test, loopwork_verdict_begin(0));
    loopstage_answer(&loopwork_verdict_stage, "verdict.json", &(loopstage_verdict){"another", "yes", "anna"});
    loopstage_answer(&loopwork_verdict_stage, "yes.another.anna.json", &(loopstage_verdict){"another", "yes", "anna"});
    CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_READING);
    loopwork_verdict_say("yes", "ben");
    CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_YES);
}

static void a_broken_answer_beside_a_yes_is_not_passed_over(ctest_t *test) {
    const ports_kfs_t files = simfs_port(&loopwork_verdict_stage.readings[0].files);
    char name[PORTS_KFS_NAME_MAX + 1u];
    core_buf_t into;
    CHECK(test, loopwork_verdict_begin(0));
    (void)core_buf_init(&into, name, sizeof name);
    looptext_put(&into, "no.");
    core_buf_put_str(&into, looptext_cut_bytes(core_str_from_cstr(loopwork_verdict_ticket()->digest), LOOPSTAGE_NAMED));
    looptext_put(&into, ".ben.json");
    CHECK(test, files.ops->replace(files.ctx, core_buf_str(&into), (ports_bytes_t){"{\"verd", 6}, 0600) == PORTS_KFS_OK);
    loopwork_verdict_say("yes", "anna");
    CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_READING);
    CHECK(test, files.ops->remove(files.ctx, core_buf_str(&into)) == PORTS_KFS_OK);
    CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_YES);
}

static void the_two_files_of_before_still_count(ctest_t *test) {
    CHECK(test, loopwork_verdict_begin(LOOPWORK_VERDICT_TWO));
    loopstage_answer(&loopwork_verdict_stage, "verdict.json", &(loopstage_verdict){loopwork_verdict_ticket()->digest, "yes", "anna"});
    loopstage_answer(&loopwork_verdict_stage, "verdict-second.json", &(loopstage_verdict){loopwork_verdict_ticket()->digest, "yes", "ben"});
    CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_YES);
    CHECK(test, loopwork_verdict_begin(0));
    loopstage_answer(&loopwork_verdict_stage, "verdict.json", &(loopstage_verdict){loopwork_verdict_ticket()->digest, "no", "anna"});
    loopwork_verdict_say("yes", "ben");
    CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_NO);
}

static bool loopwork_verdict_yes_waits(void) {
    if (!loopwork_verdict_begin(0)) return false;
    loopstage_add_settings(&loopwork_verdict_stage, "\"deploy\":\"deploy.yml\"");
    loopwork_verdict_stage.deploy = "failure";
    loopwork_verdict_stage.places = 0;
    if (!loopwork_read_settings(&loopwork_verdict_work)) return false;
    loopwork_verdict_say("yes", "anna");
    return loopwork_verdict_next() == LOOPBOOK_YES && loopwork_verdict_next() == LOOPBOOK_YES;
}

static void a_no_before_the_press_stops_it(ctest_t *test) {
    static char digest[LOOPSTAGE_NOTE];
    static const uint32_t opens[] = {0, 1, 2};
    for (size_t index = 0; index < sizeof opens / sizeof opens[0]; index++) {
        CHECK(test, loopwork_verdict_yes_waits());
        CHECK(test, looptext_copy(digest, sizeof digest, core_str_from_cstr(loopwork_verdict_ticket()->digest)));
        loopwork_verdict_stage.late_digest = digest;
        loopwork_verdict_stage.no_at_open = opens[index];
        if (opens[index] == 0) loopwork_verdict_say("no", "ben");
        loopwork_verdict_stage.deploy = "success";
        CHECK_EQ_I64(test, loopwork_verdict_next(), LOOPBOOK_NO);
        for (uint32_t round = 0; round < LOOPWORK_VERDICT_ROUNDS; round++) (void)loopwork_verdict_next();
        CHECK_EQ_I64(test, loopwork_verdict_ticket()->state, LOOPBOOK_NO);
        CHECK_EQ_U64(test, loopwork_verdict_stage.counts.publishes + loopwork_verdict_stage.counts.queues, 0);
    }
}

CTEST_SUITE("loopwork_verdict", {"a_no_stands_whoever_says_yes", a_no_stands_whoever_says_yes},
            {"two_readers_answer_beside_each_other", two_readers_answer_beside_each_other},
            {"a_no_is_found_among_many", a_no_is_found_among_many},
            {"an_answer_for_another_digest_is_none", an_answer_for_another_digest_is_none},
            {"a_broken_answer_beside_a_yes_is_not_passed_over", a_broken_answer_beside_a_yes_is_not_passed_over},
            {"a_no_before_the_press_stops_it", a_no_before_the_press_stops_it},
            {"the_two_files_of_before_still_count", the_two_files_of_before_still_count})
