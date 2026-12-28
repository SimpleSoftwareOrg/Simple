#include "apps/factory/loop/read/loopevent.h"
#include "apps/factory/loop/read/loopread.h"
#include "apps/factory/loop/read/looprules.h"
#include "apps/factory/loop/read/looptext.h"
#include "ctest/ctest.h"

enum { LOOPREAD_TEST_ARENA = 65536, LOOPREAD_TEST_TEXT = 1024, LOOPREAD_TEST_TURNS = 50 };

static loopread_rows loopread_test_rows;
static char loopread_test_text[LOOPREAD_TEST_TEXT];
static _Alignas(64) unsigned char loopread_test_memory[LOOPREAD_TEST_ARENA];

static looprules_kind loopread_test_ending(const char *text) {
    loopread_view view;
    loopread_run(core_str_from_cstr(text), &view);
    return looprules_ending(&view);
}

static void real_lines_of_the_factory(ctest_t *test) {
    static const char text[] =
        "run 84782: issue 1308, discarded after the merge, success, 2 files +57 -0, 532 s, #1359 merged 23/23\n"
        "run 51679: issue 614, discarded, success, 46 files +1135 -37, 1814 s, #1065 open, conflicts with main\n"
        "run 9: issue 5, running, 0 files +0 -0, 4 s\n(14 older runs not shown)";
    const loopread_row *row = loopread_test_rows.row;
    CHECK(test, loopread_runs(core_str_from_cstr(text), LOOPREAD_FIRST_PROJECT, &loopread_test_rows));
    CHECK_EQ_U64(test, loopread_test_rows.count, 3);
    CHECK_EQ_U64(test, row[0].run, 84782);
    CHECK_EQ_U64(test, row[0].issue, 1308);
    CHECK_EQ_U64(test, row[0].pull, 1359);
    CHECK(test, looptext_is(row[0].pull_state, "merged") && !row[0].conflict && !row[0].works);
    CHECK_EQ_U64(test, row[1].pull, 1065);
    CHECK(test, looptext_is(row[1].pull_state, "open") && row[1].conflict && !row[1].works);
    CHECK_EQ_U64(test, row[2].run, 9);
    CHECK(test, row[2].pull == 0 && row[2].works);
}

static void only_the_runs_of_one_project_are_taken(ctest_t *test) {
    const core_str_t text = core_str_from_cstr("run 9: issue 12 of project 2, running, 4 s\nrun 8: issue 7, running, 4 s\n"
                                               "run 7: issue 5 of project x, running, 1 s");
    CHECK(test, loopread_runs(text, LOOPREAD_FIRST_PROJECT, &loopread_test_rows));
    CHECK_EQ_U64(test, loopread_test_rows.count, 1);
    CHECK_EQ_U64(test, loopread_test_rows.row[0].issue, 7);
    CHECK(test, loopread_runs(text, 2, &loopread_test_rows));
    CHECK_EQ_U64(test, loopread_test_rows.count, 1);
    CHECK_EQ_U64(test, loopread_test_rows.row[0].issue, 12);
    CHECK(test, loopread_test_rows.row[0].works);
}

static void the_runs_at_work_of_all_projects_are_counted(ctest_t *test) {
    const core_str_t text = core_str_from_cstr("run 9: issue 12 of project 2 (One, two), running, 4 s\nrun 8: issue 7, preparing, 4 s\n"
                                               "run 7: issue 5 of project 2 (o/other), ready, success, 1 s\n(14 older runs not shown)");
    CHECK_EQ_U64(test, loopread_count_working(text), 2);
}

static void one_run_is_read_field_by_field(ctest_t *test) {
    static const char text[] =
        "run: 30\nissue: 7\nstate: ready\ntime: 5 s of at most 60 s\noutcome: success\ncause: none\nbase: abc\n"
        "patch: 1 file +1 -0, 120 bytes, hash 0123abcd\npull request: #17 open\npossible now: publish, discard, retry";
    loopread_view view;
    loopread_run(core_str_from_cstr(text), &view);
    CHECK(test, looptext_is(view.state, "ready") && looptext_is(view.base, "abc") && looptext_is(view.hash, "0123abcd"));
    CHECK_EQ_U64(test, view.bytes, 120);
    CHECK_EQ_U64(test, view.seconds, 5);
    CHECK_EQ_U64(test, view.pull, 17);
    CHECK(test, view.can_discard);
    CHECK_EQ_I64(test, looprules_ending(&view), LOOPRULES_GOOD);
}

static void a_pull_request_is_open_unless_it_is_said_to_be_over(ctest_t *test) {
    static const char *const over[] = {"pull request: #17 merged, checks: 3 of 3 passed", "pull request: #17 closed", "pull request: none", "state: ready"};
    static const char *const open[] = {"pull request: #17 open", "pull request: #17 unknown", "pull request: #17"};
    loopread_view view;
    for (size_t index = 0; index < sizeof over / sizeof over[0]; index++) {
        loopread_run(core_str_from_cstr(over[index]), &view);
        CHECK(test, !view.pull_open);
    }
    for (size_t index = 0; index < sizeof open / sizeof open[0]; index++) {
        loopread_run(core_str_from_cstr(open[index]), &view);
        CHECK(test, view.pull_open);
    }
}

static void every_word_has_a_rule(ctest_t *test) {
    for (looprules_kind kind = LOOPRULES_GOOD; kind < LOOPRULES_KINDS; kind++) {
        CHECK_EQ_I64(test, looprules_kind_of(core_str_from_cstr(looprules_name(kind))), kind);
        for (uint32_t before = 0; before < LOOPREAD_TEST_TURNS; before++) {
            CHECK(test, looprules_rule(kind, before).then <= LOOPRULES_STOP);
        }
    }
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_NETWORK, 0).wait, 300);
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_NETWORK, 1).wait, 600);
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_NETWORK, 2).wait, 1200);
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_LOGIN, 3).then, LOOPRULES_STOP);
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_SILENT, 0).then, LOOPRULES_AGAIN);
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_SILENT, 0).wait, 0);
    CHECK(test, !looprules_rule(LOOPRULES_SILENT, 0).bad);
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_SILENT, 1).then, LOOPRULES_ASIDE);
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_LIMIT, 39).then, LOOPRULES_AGAIN);
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_STEPS, 0).then, LOOPRULES_ON);
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_STEPS, 1).then, LOOPRULES_ASIDE);
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_LIMIT, 40).then, LOOPRULES_ASIDE);
}

static void each_state_has_its_ending(ctest_t *test) {
    static const struct {
        const char *text;
        looprules_kind kind;
    } rows[] = {
        {"state: running", LOOPRULES_WORKS},
        {"state: published\noutcome: success", LOOPRULES_PUBLISHED},
        {"state: discarded after the merge", LOOPRULES_PUBLISHED},
        {"state: failed at publish: no answer", LOOPRULES_PUBLISH},
        {"state: failed at harvest: a key or a login token is in the patch", LOOPRULES_SECRET},
        {"state: failed at prepare: no Done-when list", LOOPRULES_UNFIT},
        {"state: failed at start: no free place", LOOPRULES_NETWORK},
        {"state: failed at something new", LOOPRULES_UNKNOWN},
        {"state: agent failed\ncause: sign-in failed", LOOPRULES_LOGIN},
        {"state: agent failed\ncause: limit reached", LOOPRULES_LIMIT},
        {"state: agent failed\ncause: none", LOOPRULES_FAILED},
        {"state: crashed\ncause: the agent went silent\nexit code: 77", LOOPRULES_SILENT},
        {"state: ready\nnot finished: crashed\ncause: the agent went silent\npatch: 1 file, 9 bytes, hash 0123abcd", LOOPRULES_SILENT},
        {"state: ended without changes\ncause: none", LOOPRULES_EMPTY},
        {"state: discarded\noutcome: success", LOOPRULES_PERSON},
        {"state: ready\noutcome: success\npatch: none", LOOPRULES_UNKNOWN},
        {"state: crashed: the factory was restarted\ncause: none", LOOPRULES_LOST},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK_EQ_I64(test, loopread_test_ending(rows[index].text), rows[index].kind);
    }
}

static void the_limit_of_steps_is_an_ending_of_its_own(ctest_t *test) {
    static const struct {
        const char *text;
        looprules_kind kind;
    } rows[] = {
        {"state: ready\nnot finished: the agent was stopped\ncause: the limit of 150 steps was reached\n"
         "patch: 1 file, 9 bytes, hash 0123abcd", LOOPRULES_STEPS},
        {"state: ready\nnot finished: the agent was stopped\ncause: the limit of 150 steps was reached\npatch: none", LOOPRULES_PERSON},
        {"state: discarded\nnot finished: the agent was stopped\ncause: the limit of 150 steps was reached\n"
         "patch: 1 file, 9 bytes, hash 0123abcd", LOOPRULES_PERSON},
        {"state: ready\nnot finished: the agent was stopped\ncause: the limit of money was reached\npatch: 1 file, 9 bytes, hash 0123abcd", LOOPRULES_PERSON},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK_EQ_I64(test, loopread_test_ending(rows[index].text), rows[index].kind);
    }
}

static looprules_kind loopread_test_early(const char *const part[3]) {
    core_buf_t into;
    (void)core_buf_init(&into, loopread_test_text, sizeof loopread_test_text);
    looptext_put(&into, part[0]);
    looptext_put(&into, "\ntokens: ");
    looptext_put(&into, part[1]);
    looptext_put(&into, "\npatch: ");
    looptext_put(&into, part[2]);
    return loopread_test_ending(core_buf_cstr(&into));
}

static void only_66_without_tokens_and_patch_is_the_machine(ctest_t *test) {
    static const char early[] = "state: crashed\ncause: exit code\nexit code: 66";
    static const char none[] = "input 0, output 0, reasoning 0, cache read 0, cache write 0";
    static const struct {
        const char *part[3];
        looprules_kind kind;
    } rows[] = {
        {{early, none, "0 files +0 -0, 0 bytes, patch refused (empty)\nAccording to the agent's output: no last message, 0 commands"}, LOOPRULES_MACHINE},
        {{early, none, "none\nAccording to the agent's output: no last message, 0 commands"}, LOOPRULES_MACHINE},
        {{"state: crashed\ncause: exit code\nexit code: 65", none, "none\nAccording to the agent's output: no last message, 0 commands"}, LOOPRULES_FAILED},
        {{early, "input 0, output 0, cache read 10", "none\nAccording to the agent's output: no last message, 0 commands"}, LOOPRULES_FAILED},
        {{early, "", "none\nAccording to the agent's output: no last message, 0 commands"}, LOOPRULES_FAILED},
        {{early, none, "1 files +1 -0, 10 bytes, hash a9efda40\nAccording to the agent's output: no last message, 0 commands"}, LOOPRULES_FAILED},
        {{early, none, "3 files +9 -1, 900 bytes, patch refused (a denied path)\nAccording to the agent's output: no last message, 0 commands"},
         LOOPRULES_FAILED},
        {{early, none, "0 files +0 -0, 0 bytes, patch refused (malformed)\nAccording to the agent's output: no last message, 0 commands"},
         LOOPRULES_FAILED},
        {{early, none, "none\nAccording to the agent's output: no last message, 10 commands"}, LOOPRULES_FAILED},
        {{early, none, "none\nAccording to the agent's output: no last message, at least 0 commands"}, LOOPRULES_FAILED},
        {{early, none, "none\nAccording to the agent's output: a last message, 0 commands"}, LOOPRULES_FAILED},
        {{early, none, "none\nThe agent's output was not read: the factory restarted first"}, LOOPRULES_FAILED},
        {{"state: agent failed\ncause: sign-in failed\nexit code: 66", none, "none\nAccording to the agent's output: no last message, 0 commands"},
         LOOPRULES_LOGIN},
        {{"state: discarded\noutcome: agent failed\ncause: exit code\nexit code: 66", none,
          "none\nAccording to the agent's output: no last message, 0 commands"},
         LOOPRULES_FAILED},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) CHECK_EQ_I64(test, loopread_test_early(rows[index].part), rows[index].kind);
}

static void words_that_are_still_to_come_are_waited_for(ctest_t *test) {
    static const char *const said[] = {"The agent's output is being read",
                                       "The agent's output was not read: an older version made the run, or too many were open",
                                       "The agent's output was not read: too many programs were running",
                                       "According to the agent's output: no last message, 0 commands"};
    for (size_t index = 0; index < sizeof said / sizeof said[0]; index++) {
        loopread_view view;
        core_buf_t into;
        CHECK(test, core_buf_init(&into, loopread_test_text, sizeof loopread_test_text));
        looptext_put(&into, "state: crashed\ncause: exit code\nexit code: 66\ntokens: input 0, output 0\npatch: none\n");
        looptext_put(&into, said[index]);
        loopread_run(core_buf_str(&into), &view);
        CHECK(test, view.untold == (index < 2));
        CHECK(test, view.not_ready == (index == 3));
    }
}

static void an_event_keeps_its_form(ctest_t *test) {
    static const char line[] =
        "{\"at\": 5, \"what\": \"ended\", \"issue\": 7, \"run\": 20, \"kind\": \"lost\", \"then\": \"again\", \"wait\": 0, "
        "\"bad\": false, \"seconds\": 4, \"state\": \"x\", \"cause\": \"\", \"later key\": [1]}";
    core_arena_t arena;
    core_buf_t into;
    loopevent event;
    CHECK(test, core_arena_init(&arena, loopread_test_memory, sizeof loopread_test_memory));
    CHECK(test, core_buf_init(&into, loopread_test_text, sizeof loopread_test_text));
    CHECK(test, loopevent_read(&arena, core_str_from_cstr(line), &event));
    CHECK(test, loopevent_write(&event, &into));
    CHECK_EQ_STR(test, core_buf_cstr(&into),
                 "{\"at\":5,\"what\":\"ended\",\"issue\":7,\"run\":20,\"wait\":0,\"seconds\":4,\"kind\":\"lost\",\"then\":\"again\","
                 "\"state\":\"x\",\"cause\":\"\",\"bad\":false}");
    CHECK(test, !loopevent_read(&arena, core_str_from_cstr("{\"at\":5,\"what\":\"started\",\"issue\":7}"), &event));
    CHECK(test, !loopevent_read(&arena, core_str_from_cstr("{\"what\":\"go\"}"), &event));
    CHECK(test, loopevent_read_order(&arena, core_str_from_cstr("{\"what\":\"go\"}"), &event));
}

static void a_cut_keeps_whole_characters(ctest_t *test) {
    char text[4];
    CHECK_EQ_U64(test, looptext_cut(core_str_from_cstr("a\xc3\xa9z"), 2).len, 3);
    looptext_fit(text, sizeof text, core_str_from_cstr("ab\xc3\xa9"));
    CHECK_EQ_STR(test, text, "ab");
}

static void a_run_of_a_project_with_a_name_is_read(ctest_t *test) {
    static loopread_rows rows;
    const core_str_t text = core_str_from_cstr("run 9: issue 12 of project 2 (One, two), running, 4 s\nrun 8: issue 7, running, 4 s\n"
                                               "run 7: issue 5 of project 2 (never closed, running, 1 s");
    CHECK(test, loopread_runs(text, 2, &rows));
    CHECK_EQ_U64(test, rows.count, 1);
    CHECK_EQ_U64(test, rows.row[0].issue, 12);
    CHECK(test, rows.row[0].works);
}

CTEST_SUITE("loopread", {"a_run_of_a_project_with_a_name_is_read", a_run_of_a_project_with_a_name_is_read},
            {"real_lines_of_the_factory", real_lines_of_the_factory},
            {"only_the_runs_of_one_project_are_taken", only_the_runs_of_one_project_are_taken},
            {"the_runs_at_work_of_all_projects_are_counted", the_runs_at_work_of_all_projects_are_counted},
            {"one_run_is_read_field_by_field", one_run_is_read_field_by_field},
            {"a_pull_request_is_open_unless_it_is_said_to_be_over", a_pull_request_is_open_unless_it_is_said_to_be_over},
            {"every_word_has_a_rule", every_word_has_a_rule},
            {"each_state_has_its_ending", each_state_has_its_ending},
            {"the_limit_of_steps_is_an_ending_of_its_own", the_limit_of_steps_is_an_ending_of_its_own}, {"an_event_keeps_its_form", an_event_keeps_its_form},
            {"only_66_without_tokens_and_patch_is_the_machine", only_66_without_tokens_and_patch_is_the_machine},
            {"words_that_are_still_to_come_are_waited_for", words_that_are_still_to_come_are_waited_for},
            {"a_cut_keeps_whole_characters", a_cut_keeps_whole_characters})
