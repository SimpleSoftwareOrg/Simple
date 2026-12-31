#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum {
    LOOPWORK_STEPS_ROUNDS = 40,
    LOOPWORK_STEPS_ROUND_MS = 400000,
    LOOPWORK_STEPS_SECOND_MS = 1000,
    LOOPWORK_STEPS_LONG = 4096,
    LOOPWORK_STEPS_POINTS = 40,
    LOOPWORK_STEPS_MOST = 2000
};

static loopwork loopwork_steps_work;
static loopstage loopwork_steps_stage;
static char loopwork_steps_text[LOOPSTAGE_TEXT];

static const char loopwork_steps_ended[] =
    "ready\nnot finished: the agent was stopped\nstep limit: 150\noutcome: stopped before the end\ncause: the limit of 150 steps was reached";

static bool loopwork_steps_open(void) {
    loopwork *work = &loopwork_steps_work;
    return loopwork_open(work, &loopwork_steps_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static const loopbook_ticket *loopwork_steps_ticket(void) {
    static const loopbook_ticket none;
    const loopbook_ticket *ticket = loopbook_find(&loopwork_steps_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket : &none;
}

static bool loopwork_steps_begin(void) {
    loopstage_init(&loopwork_steps_stage);
    loopwork_steps_stage.end_state = loopwork_steps_ended;
    return loopwork_steps_open();
}

static bool loopwork_steps_until(loopbook_state state) {
    for (uint32_t round = 0; round < LOOPWORK_STEPS_ROUNDS && loopwork_steps_ticket()->state != state; round++) {
        loopwork_steps_stage.now += LOOPWORK_STEPS_ROUND_MS;
        loopwork_round(&loopwork_steps_work);
    }
    return loopwork_steps_ticket()->state == state;
}

static bool loopwork_steps_asks(const char *words) {
    const ports_kfs_t home = simfs_port(&loopwork_steps_stage.home.files);
    size_t length = 0;
    if (home.ops->read_all(home.ctx, core_str_from_cstr("asks.log"),
            (ports_room_t){loopwork_steps_text, sizeof loopwork_steps_text}, &length) != PORTS_KFS_OK) return false;
    return core_str_find((core_str_t){loopwork_steps_text, length}, core_str_from_cstr(words)) != CORE_NPOS;
}

static void the_same_patch_goes_on_and_knows_why(ctest_t *test) {
    CHECK(test, loopwork_steps_begin());
    loopwork_steps_stage.issue_body = "Goal\\n\\n**Done when**\\n- [ ] it works\\n- [ ] a test\\n  proves it\\n\\nNot part of it: more.\\n";
    CHECK(test, loopwork_steps_until(LOOPBOOK_NO));
    CHECK_EQ_STR(test, loopwork_steps_ticket()->note,
                 "The last run was stopped before it was finished: the limit of 150 steps was reached. Its patch is in the tree. "
                 "Nobody has judged the patch as it is now, and nobody knows which points of the issue it meets. "
                 "Go through the points below: for each, look in the tree whether it is met and which test proves it. "
                 "Then do what is missing, and keep what is right. Leave enough steps for the checks and the report.\n"
                 "> - [ ] it works\n> - [ ] a test\n>   proves it\n");
    CHECK_EQ_U64(test, loopwork_steps_ticket()->nos + loopwork_steps_ticket()->failures + loopwork_steps_work.book.results, 0);
    loopwork_steps_stage.end_state = NULL;
    CHECK(test, loopwork_steps_until(LOOPBOOK_READING));
    CHECK_EQ_U64(test, loopwork_steps_stage.counts.starts, 2);
    CHECK_EQ_U64(test, loopwork_steps_stage.counts.agains, 1);
}

static void the_second_limit_is_for_a_person(ctest_t *test) {
    CHECK(test, loopwork_steps_begin());
    CHECK(test, loopwork_steps_until(LOOPBOOK_ASIDE));
    CHECK_EQ_U64(test, loopwork_steps_stage.counts.starts, 2);
    CHECK_EQ_U64(test, loopwork_steps_stage.counts.agains, 1);
    CHECK_EQ_U64(test, loopwork_steps_work.book.results, 1);
    CHECK(test, loopwork_steps_asks("ASIDE #7 run 30: steps (ready)"));
}

static void an_ending_waits_for_the_issue(ctest_t *test) {
    CHECK(test, loopwork_steps_begin());
    CHECK(test, loopwork_steps_until(LOOPBOOK_WORKS));
    loopwork_steps_stage.issue_body = "\\";
    for (uint32_t round = 0; round < 3; round++) {
        loopwork_steps_stage.now += LOOPWORK_STEPS_ROUND_MS;
        loopwork_round(&loopwork_steps_work);
    }
    CHECK_EQ_I64(test, loopwork_steps_ticket()->state, LOOPBOOK_WORKS);
    loopwork_steps_stage.issue_body = "## Done when\\n- [ ] it works\\n";
    CHECK(test, loopwork_steps_until(LOOPBOOK_NO));
}

static void loopwork_steps_rounds(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_steps_stage.now += LOOPWORK_STEPS_ROUND_MS;
        loopwork_round(&loopwork_steps_work);
    }
}

static void loopwork_steps_say_no(const char *note) {
    loopwork_steps_stage.note = note;
    loopstage_say(&loopwork_steps_stage, loopwork_steps_ticket()->run, loopwork_steps_ticket()->digest, "no");
}

static void a_fresh_start_was_asked_nothing(ctest_t *test) {
    CHECK(test, loopwork_steps_begin());
    loopwork_steps_stage.end_state = NULL;
    CHECK(test, loopwork_steps_until(LOOPBOOK_READING));
    loopwork_steps_say_no("give the row a name");
    CHECK(test, loopwork_steps_until(LOOPBOOK_NO));
    loopwork_steps_stage.end_state = "crashed: the factory was restarted";
    CHECK(test, loopwork_steps_until(LOOPBOOK_WORKS) && loopwork_steps_until(LOOPBOOK_AGAIN));
    loopwork_steps_stage.end_state = loopwork_steps_ended;
    CHECK(test, loopwork_steps_until(LOOPBOOK_NO));
    CHECK(test, strstr(loopwork_steps_ticket()->note, "It had been asked") == NULL);
}

static const char *loopwork_steps_many(char *text, const char *first, const char *words) {
    core_buf_t into;
    (void)core_buf_init(&into, text, LOOPWORK_STEPS_LONG);
    looptext_put(&into, first);
    for (uint32_t line = 0; line < LOOPWORK_STEPS_POINTS; line++) looptext_put(&into, words);
    return core_buf_cstr(&into);
}

static bool loopwork_steps_after_a_no(const char *asked) {
    loopwork_steps_stage.end_state = NULL;
    if (!loopwork_steps_until(LOOPBOOK_READING)) return false;
    loopwork_steps_say_no(asked);
    if (!loopwork_steps_until(LOOPBOOK_NO)) return false;
    loopwork_steps_stage.end_state = loopwork_steps_ended;
    return loopwork_steps_until(LOOPBOOK_WORKS) && loopwork_steps_until(LOOPBOOK_NO);
}

static void what_a_no_asked_for_goes_on(ctest_t *test) {
    CHECK(test, loopwork_steps_begin());
    CHECK(test, loopwork_steps_after_a_no("give the row a name\\nand a test"));
    CHECK(test, strstr(loopwork_steps_ticket()->note, "It had been asked to do this, and nobody knows whether it is done:\n"
                                                      "> give the row a name\n> and a test\nDo that first") != NULL);
    CHECK(test, loopwork_steps_until(LOOPBOOK_ASIDE));
    CHECK_EQ_U64(test, loopwork_steps_stage.counts.starts, 3);
}

static void the_note_has_its_limit(ctest_t *test) {
    static char points[LOOPWORK_STEPS_LONG];
    static char asked[LOOPWORK_STEPS_LONG];
    const char *note;
    CHECK(test, loopwork_steps_begin());
    loopwork_steps_stage.issue_body = loopwork_steps_many(points, "## Done when\\n", "- [ ] a point that says what has to be true at the end\\n");
    CHECK(test, loopwork_steps_after_a_no(loopwork_steps_many(asked, "", "one thing that was asked for in the reading ")));
    note = loopwork_steps_ticket()->note;
    CHECK(test, strlen(note) <= LOOPWORK_STEPS_MOST);
    CHECK(test, strlen(note) > LOOPWORK_STEPS_MOST - 100u);
    CHECK(test, strstr(note, "> (more was said, it is cut here)\nDo that first") != NULL);
    CHECK(test, strstr(note, "> (the other points stand in the issue)\n") != NULL);
}

static void steps_and_other_endings_come_to_an_end(ctest_t *test) {
    CHECK(test, loopwork_steps_begin());
    CHECK(test, loopwork_steps_until(LOOPBOOK_NO));
    loopwork_steps_stage.end_state = "the model's limit is reached";
    CHECK(test, loopwork_steps_until(LOOPBOOK_AGAIN));
    loopwork_steps_stage.end_state = loopwork_steps_ended;
    CHECK(test, loopwork_steps_until(LOOPBOOK_ASIDE));
    CHECK_EQ_U64(test, loopwork_steps_stage.counts.starts, 3);
    CHECK(test, loopwork_steps_asks("ASIDE #7 run 40: steps (ready)"));
}

static bool loopwork_steps_begin_after(uint32_t endings) {
    static char journal[LOOPSTAGE_TEXT];
    core_buf_t text;
    (void)core_buf_init(&text, journal, sizeof journal);
    for (uint32_t turn = 0; turn < endings; turn++) {
        looptext_put(&text, "{\"at\":1,\"what\":\"ended\",\"issue\":7,\"run\":1,\"kind\":\"");
        looptext_put(&text, turn % 2u == 0 ? "network" : "lost");
        looptext_put(&text, "\",\"then\":\"again\"}\n");
    }
    loopstage_init(&loopwork_steps_stage);
    loopstage_put(&loopwork_steps_stage, "journal.jsonl", core_buf_cstr(&text));
    return loopwork_steps_open();
}

static void the_eleventh_ending_is_said_as_such(ctest_t *test) {
    CHECK(test, loopwork_steps_begin_after(LOOPBOOK_ENDS));
    loopwork_steps_stage.end_state = "agent failed\noutcome: agent failed\ncause: exit code\nexit code: 66\ntokens: input 0, output 0\npatch: none\n"
                                     "According to the agent's output: no last message, 0 commands";
    CHECK(test, loopwork_steps_until(LOOPBOOK_ASIDE));
    CHECK(test, loopwork_steps_asks("ASIDE #7 run 20: machine ("));
    CHECK(test, loopwork_steps_asks("), 11 runs of this ticket have ended, whatever their reasons"));
    CHECK(test, !loopwork_steps_asks("PERSON #7"));
}

static void the_tenth_ending_is_not_said_as_too_many(ctest_t *test) {
    CHECK(test, loopwork_steps_begin_after(LOOPBOOK_ENDS - 2u));
    loopwork_steps_stage.end_state = loopwork_steps_ended;
    CHECK(test, loopwork_steps_until(LOOPBOOK_ASIDE));
    CHECK_EQ_U64(test, loopwork_steps_ticket()->ends, LOOPBOOK_ENDS);
    CHECK(test, loopwork_steps_asks("ASIDE #7 run 30: steps (ready)"));
    CHECK(test, !loopwork_steps_asks("runs of this ticket have ended"));
}

static void a_conflict_after_ten_endings_is_for_a_person(ctest_t *test) {
    CHECK(test, loopwork_steps_begin_after(LOOPBOOK_ENDS));
    loopwork_steps_stage.conflicts = true;
    CHECK(test, loopwork_steps_until(LOOPBOOK_READING));
    loopstage_say(&loopwork_steps_stage, loopwork_steps_ticket()->run, loopwork_steps_ticket()->digest, "yes");
    CHECK(test, loopwork_steps_until(LOOPBOOK_ASIDE));
    CHECK_EQ_U64(test, loopwork_steps_stage.counts.starts, 1);
    CHECK_EQ_U64(test, loopwork_steps_stage.counts.leaves, 0);
    CHECK(test, loopwork_steps_asks("HAND #7 pull request #1020 conflicts with main, and its runs have ended too often"));
}

static void a_refused_try_is_for_a_person(ctest_t *test) {
    CHECK(test, loopwork_steps_begin());
    loopwork_steps_stage.again_refused = "refused: three tries for one patch";
    CHECK(test, loopwork_steps_until(LOOPBOOK_ASIDE));
    CHECK(test, loopwork_steps_asks("ASIDE #7 run 20: no other try: refused: three tries for one patch"));
    CHECK_EQ_U64(test, loopwork_steps_work.book.results, 1);
}

static void a_closed_issue_gets_no_other_try(ctest_t *test) {
    static const char *const words[] = {"no", NULL};
    for (uint32_t row = 0; row < sizeof words / sizeof words[0]; row++) {
        CHECK(test, loopwork_steps_begin());
        if (words[row] != NULL) loopwork_steps_stage.end_state = NULL;
        CHECK(test, loopwork_steps_until(words[row] != NULL ? LOOPBOOK_READING : LOOPBOOK_WORKS));
        loopwork_steps_stage.issue_closed = true;
        if (words[row] != NULL) loopwork_steps_say_no("do it");
        CHECK(test, loopwork_steps_until(LOOPBOOK_ASIDE));
        CHECK_EQ_U64(test, loopwork_steps_stage.counts.starts, 1);
        CHECK(test, loopwork_steps_asks("ASIDE #7 run 20: the issue is closed, so there is no other try"));
    }
}

static void an_issue_that_cannot_be_read_is_for_a_person(ctest_t *test) {
    CHECK(test, loopwork_steps_begin());
    CHECK(test, loopwork_steps_until(LOOPBOOK_WORKS));
    loopwork_steps_stage.lost_issue = "7";
    loopwork_steps_stage.silent = true;
    loopwork_steps_rounds(LOOPWORK_STEPS_ROUNDS);
    CHECK_EQ_I64(test, loopwork_steps_ticket()->state, LOOPBOOK_WORKS);
    CHECK(test, loopwork_steps_asks("HANG #7: gh issue"));
    loopwork_steps_stage.silent = false;
    loopwork_steps_rounds(4);
    CHECK_EQ_I64(test, loopwork_steps_ticket()->state, LOOPBOOK_WORKS);
    loopwork_steps_rounds(1);
    CHECK_EQ_I64(test, loopwork_steps_ticket()->state, LOOPBOOK_ASIDE);
    CHECK_EQ_U64(test, loopwork_steps_work.book.results, 1);
    CHECK(test, loopwork_steps_asks("ASIDE #7 run 20: the issue cannot be read: gh issue"));
}

static void a_used_up_limit_of_github_is_no_refusal(ctest_t *test) {
    static const char *const left[] = {"0\n", "null\n"};
    for (size_t row = 0; row < sizeof left / sizeof left[0]; row++) {
        CHECK(test, loopwork_steps_begin());
        CHECK(test, loopwork_steps_until(LOOPBOOK_WORKS));
        loopwork_steps_stage.lost_issue = "7";
        loopwork_steps_stage.left = left[row];
        loopwork_steps_rounds(LOOPWORK_STEPS_ROUNDS);
        CHECK_EQ_I64(test, loopwork_steps_ticket()->state, LOOPBOOK_WORKS);
        loopwork_steps_stage.left = NULL;
        CHECK(test, loopwork_steps_until(LOOPBOOK_ASIDE));
    }
}

static void after_a_no_an_issue_that_cannot_be_read_is_for_a_person(ctest_t *test) {
    CHECK(test, loopwork_steps_begin());
    loopwork_steps_stage.end_state = NULL;
    CHECK(test, loopwork_steps_until(LOOPBOOK_READING));
    loopwork_steps_stage.lost_issue = "7";
    loopwork_steps_say_no("give the row a name");
    CHECK(test, loopwork_steps_until(LOOPBOOK_NO));
    for (uint32_t round = 0; round < LOOPWORK_STEPS_ROUNDS; round++) {
        loopwork_steps_stage.now += LOOPWORK_STEPS_SECOND_MS;
        loopwork_round(&loopwork_steps_work);
    }
    CHECK_EQ_I64(test, loopwork_steps_ticket()->state, LOOPBOOK_NO);
    loopwork_steps_rounds(LOOPWORK_STEPS_ROUNDS);
    CHECK_EQ_I64(test, loopwork_steps_ticket()->state, LOOPBOOK_ASIDE);
    CHECK_EQ_U64(test, loopwork_steps_stage.counts.agains, 0);
    CHECK(test, loopwork_steps_asks("ASIDE #7 run 20: the issue cannot be read: gh issue"));
}

static void killed_after_any_step_it_goes_on_once(ctest_t *test) {
    enum { STEPS = 60 };
    for (uint32_t step = 1; step <= STEPS; step++) {
        CHECK(test, loopwork_steps_begin());
        loopwork_steps_stage.dies_at = loopwork_steps_stage.steps + step;
        (void)loopwork_steps_until(LOOPBOOK_ASIDE);
        if (loopstage_is_dead(&loopwork_steps_stage)) CHECK(test, loopstage_revive(&loopwork_steps_stage) && loopwork_steps_open());
        loopwork_steps_stage.dies_at = 0;
        CHECK(test, loopwork_steps_until(LOOPBOOK_ASIDE));
        CHECK_EQ_U64(test, loopwork_steps_stage.counts.starts, 2);
        CHECK_EQ_U64(test, loopwork_steps_stage.counts.agains, 1);
    }
}

CTEST_SUITE("loopwork_steps", {"the_same_patch_goes_on_and_knows_why", the_same_patch_goes_on_and_knows_why},
            {"the_second_limit_is_for_a_person", the_second_limit_is_for_a_person},
            {"an_ending_waits_for_the_issue", an_ending_waits_for_the_issue},
            {"what_a_no_asked_for_goes_on", what_a_no_asked_for_goes_on},
            {"a_fresh_start_was_asked_nothing", a_fresh_start_was_asked_nothing},
            {"the_note_has_its_limit", the_note_has_its_limit},
            {"steps_and_other_endings_come_to_an_end", steps_and_other_endings_come_to_an_end},
            {"the_tenth_ending_is_not_said_as_too_many", the_tenth_ending_is_not_said_as_too_many},
            {"the_eleventh_ending_is_said_as_such", the_eleventh_ending_is_said_as_such},
            {"a_conflict_after_ten_endings_is_for_a_person", a_conflict_after_ten_endings_is_for_a_person},
            {"a_refused_try_is_for_a_person", a_refused_try_is_for_a_person},
            {"a_closed_issue_gets_no_other_try", a_closed_issue_gets_no_other_try},
            {"an_issue_that_cannot_be_read_is_for_a_person", an_issue_that_cannot_be_read_is_for_a_person},
            {"a_used_up_limit_of_github_is_no_refusal", a_used_up_limit_of_github_is_no_refusal},
            {"after_a_no_an_issue_that_cannot_be_read_is_for_a_person", after_a_no_an_issue_that_cannot_be_read_is_for_a_person},
            {"killed_after_any_step_it_goes_on_once", killed_after_any_step_it_goes_on_once})
