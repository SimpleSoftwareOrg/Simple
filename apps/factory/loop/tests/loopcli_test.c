#include "apps/factory/loop/loopcli.h"

#include <string.h>

#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPCLI_TEST_TEXT = 4096, LOOPCLI_TEST_WORDS = 7 };

static loopwork loopcli_test_work;
static loopstage loopcli_test_stage;
static char loopcli_test_text[LOOPCLI_TEST_TEXT];
static bool loopcli_test_locked;

static bool loopcli_test_lock(void *context) {
    const bool *locked = context;
    return !*locked;
}

static loopcli_end loopcli_test_do(const char *what, const char *const *words, uint32_t count) {
    const loopcli cli = {.work = &loopcli_test_work,
                         .world = &loopcli_test_stage.world,
                         .lock = loopcli_test_lock,
                         .context = &loopcli_test_locked};
    const loopcli_words more = {words, count};
    return loopcli_run(&cli, what, &more);
}

static const char *loopcli_test_file(const ports_kfs_t *files, const char *name) {
    size_t length = 0;
    if (files->ops->read_all(files->ctx, core_str_from_cstr(name), (ports_room_t){loopcli_test_text, sizeof loopcli_test_text - 1u}, &length) != PORTS_KFS_OK) {
        return "no file";
    }
    loopcli_test_text[length] = '\0';
    return loopcli_test_text;
}

static const char *loopcli_test_home(const char *name) {
    const ports_kfs_t home = simfs_port(&loopcli_test_stage.home.files);
    return loopcli_test_file(&home, name);
}

static void a_stop_says_its_words_and_go_takes_it_away(ctest_t *test) {
    static const char *const words[] = {"until", "noon"};
    static const char *const runs[] = {"--runs", "now"};
    loopstage_init(&loopcli_test_stage);
    CHECK_EQ_I64(test, loopcli_test_do("stop", words, 2), LOOPCLI_DONE);
    CHECK_EQ_STR(test, loopcli_test_home("STOP"), "until noon");
    CHECK_EQ_I64(test, loopcli_test_do("stop", words, 0), LOOPCLI_DONE);
    CHECK_EQ_STR(test, loopcli_test_home("STOP"), "stop");
    CHECK_EQ_I64(test, loopcli_test_do("stop", runs, 2), LOOPCLI_DONE);
    CHECK_EQ_STR(test, loopcli_test_home("STOP"), "runs");
    CHECK_EQ_I64(test, loopcli_test_do("go", words, 0), LOOPCLI_DONE);
    CHECK_EQ_STR(test, loopcli_test_home("STOP"), "no file");
    CHECK_EQ_STR(test, loopcli_test_home("orders"), "{\"what\":\"go\"}\n");
}

static void a_stop_has_three_kinds(ctest_t *test) {
    static const struct {
        const char *word[3];
        uint32_t count;
        const char *file;
    } rows[] = {
        {{"--starts"}, 1, "starts:"},
        {{"--starts", "a", "release"}, 3, "starts: a release"},
        {{"--starts", "runs"}, 2, "starts: runs"},
        {{"starts:", "a", "release"}, 3, "stop: starts: a release"},
        {{" starts: a release"}, 1, "stop: starts: a release"},
        {{"runs"}, 1, "stop: runs"},
        {{" "}, 1, "stop"},
        {{"--start"}, 1, "--start"},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        loopstage_init(&loopcli_test_stage);
        CHECK_EQ_I64(test, loopcli_test_do("stop", rows[index].word, rows[index].count), LOOPCLI_DONE);
        CHECK_EQ_STR(test, loopcli_test_home("STOP"), rows[index].file);
    }
}

static void words_become_orders(ctest_t *test) {
    static const char *const words[] = {"7"};
    static const char *const wrong[] = {"7x"};
    loopstage_init(&loopcli_test_stage);
    CHECK_EQ_I64(test, loopcli_test_do("retry", words, 1), LOOPCLI_DONE);
    CHECK_EQ_I64(test, loopcli_test_do("first", words, 1), LOOPCLI_DONE);
    CHECK_EQ_I64(test, loopcli_test_do("free", words, 1), LOOPCLI_DONE);
    CHECK_EQ_STR(test, loopcli_test_home("orders"),
                 "{\"what\":\"retry\",\"issue\":7}\n{\"what\":\"word\",\"for\":7,\"word\":\"first\"}\n{\"what\":\"word\",\"for\":7,\"word\":\"free\"}\n");
    CHECK_EQ_I64(test, loopcli_test_do("retry", wrong, 1), LOOPCLI_USAGE);
    CHECK_EQ_I64(test, loopcli_test_do("later", words, 0), LOOPCLI_USAGE);
    CHECK_EQ_I64(test, loopcli_test_do("what", words, 1), LOOPCLI_USAGE);
}

static void a_hold_is_only_for_a_ticket_that_is_known(ctest_t *test) {
    static const char *const known[][1] = {{"7"}, {"8"}, {"9"}};
    static const char *const unknown[] = {"99"};
    loopstage_init(&loopcli_test_stage);
    loopstage_put(&loopcli_test_stage, "journal.jsonl",
                  "{\"at\": 1, \"what\": \"started\", \"issue\": 8, \"run\": 20}\n{\"at\": 1, \"what\": \"word\", \"for\": 9, \"word\": \"first\"}\n");
    CHECK_EQ_I64(test, loopcli_test_do("hold", unknown, 1), LOOPCLI_WRONG);
    CHECK(test, strstr(loopcli_test_stage.said, "no such ticket") != NULL);
    CHECK_EQ_STR(test, loopcli_test_home("orders"), "no file");
    CHECK_EQ_I64(test, loopcli_test_do("hold", unknown, 0), LOOPCLI_USAGE);
    for (size_t index = 0; index < sizeof known / sizeof known[0]; index++) CHECK_EQ_I64(test, loopcli_test_do("hold", known[index], 1), LOOPCLI_DONE);
    CHECK_EQ_STR(test, loopcli_test_home("orders"),
                 "{\"what\":\"word\",\"for\":7,\"word\":\"hold\"}\n{\"what\":\"word\",\"for\":8,\"word\":\"hold\"}\n"
                 "{\"what\":\"word\",\"for\":9,\"word\":\"hold\"}\n");
}

static void loopcli_test_ask(ports_kfs_t *files) {
    static const char request[] = "{\"digest\": \"aa\"}";
    loopstage_init(&loopcli_test_stage);
    loopstage_put(&loopcli_test_stage, "journal.jsonl",
                  "{\"at\": 1, \"what\": \"started\", \"issue\": 7, \"run\": 20}\n"
                  "{\"at\": 1, \"what\": \"asked_reading\", \"issue\": 7, \"run\": 20, \"digest\": \"aa\"}\n");
    *files = simfs_port(&loopcli_test_stage.readings[0].files);
    (void)files->ops->replace(files->ctx, core_str_from_cstr("request.json"), (ports_bytes_t){request, strlen(request)}, 0600);
}

static void a_verdict_is_only_for_the_digest_that_was_asked(ctest_t *test) {
    static const char *const yes[LOOPCLI_TEST_WORDS] = {"20", "aa", "yes", "--reader", "anna", "--closes", "--second"};
    static const char *const other[LOOPCLI_TEST_WORDS] = {"20", "ab", "yes", "--reader", "anna"};
    static const char *const bare[LOOPCLI_TEST_WORDS] = {"20", "aa", "no"};
    static const char *const maybe[LOOPCLI_TEST_WORDS] = {"20", "aa", "maybe", "--reader", "ben"};
    static const char *const noted[LOOPCLI_TEST_WORDS] = {"20", "aa", "no", "note"};
    ports_kfs_t files;
    loopstage_init(&loopcli_test_stage);
    CHECK_EQ_I64(test, loopcli_test_do("verdict", yes, 7), LOOPCLI_WRONG);
    loopcli_test_ask(&files);
    CHECK_EQ_I64(test, loopcli_test_do("verdict", other, 5), LOOPCLI_WRONG);
    CHECK_EQ_I64(test, loopcli_test_do("verdict", bare, 3), LOOPCLI_WRONG);
    CHECK_EQ_I64(test, loopcli_test_do("verdict", maybe, 5), LOOPCLI_WRONG);
    CHECK_EQ_I64(test, loopcli_test_do("verdict", yes, 2), LOOPCLI_USAGE);
    CHECK_EQ_STR(test, loopcli_test_file(&files, "yes.aa.anna.json"), "no file");
    CHECK_EQ_I64(test, loopcli_test_do("verdict", yes, 7), LOOPCLI_DONE);
    CHECK_EQ_STR(test, loopcli_test_file(&files, "yes.aa.anna.json"),
                 "{\"digest\":\"aa\",\"verdict\":\"yes\",\"closes\":true,\"reader\":\"anna\",\"note\":\"\"}");
    CHECK_EQ_I64(test, loopcli_test_do("verdict", noted, 4), LOOPCLI_DONE);
    CHECK_EQ_STR(test, loopcli_test_file(&files, "no.aa._.json"),
                 "{\"digest\":\"aa\",\"verdict\":\"no\",\"closes\":false,\"note\":\"gate judge\"}");
}

static void a_yes_names_its_reader_and_a_no_is_kept_beside_it(ctest_t *test) {
    static const char *const nameless[LOOPCLI_TEST_WORDS] = {"20", "aa", "yes"};
    static const char *const cut[LOOPCLI_TEST_WORDS] = {"20", "aa", "yes", "--reader"};
    static const char *const loud[LOOPCLI_TEST_WORDS] = {"20", "aa", "yes", "--reader", "--closes"};
    static const char *const never[LOOPCLI_TEST_WORDS] = {"20", "aa", "no", "--reader", "ben", "note"};
    static const char *const person[LOOPCLI_TEST_WORDS] = {"20", "aa", "yes", "--person", "ben"};
    ports_kfs_t files;
    loopcli_test_ask(&files);
    CHECK_EQ_I64(test, loopcli_test_do("verdict", nameless, 3), LOOPCLI_WRONG);
    CHECK_EQ_I64(test, loopcli_test_do("verdict", cut, 4), LOOPCLI_WRONG);
    CHECK_EQ_I64(test, loopcli_test_do("verdict", loud, 5), LOOPCLI_WRONG);
    CHECK_EQ_I64(test, loopcli_test_do("verdict", never, 6), LOOPCLI_DONE);
    CHECK_EQ_I64(test, loopcli_test_do("verdict", person, 5), LOOPCLI_DONE);
    CHECK_EQ_STR(test, loopcli_test_file(&files, "no.aa.ben.json"),
                 "{\"digest\":\"aa\",\"verdict\":\"no\",\"closes\":false,\"reader\":\"ben\",\"note\":\"gate judge\"}");
    CHECK_EQ_STR(test, loopcli_test_file(&files, "yes.aa.ben.json"),
                 "{\"digest\":\"aa\",\"verdict\":\"yes\",\"closes\":false,\"reader\":\"ben\",\"person\":true,\"note\":\"\"}");
}

static void loopcli_test_add(const char *line) {
    const ports_kfs_t home = simfs_port(&loopcli_test_stage.home.files);
    (void)home.ops->append_sync(home.ctx, core_str_from_cstr("journal.jsonl"), line, strlen(line));
}

static void a_no_that_comes_too_late_is_told_so(ctest_t *test) {
    static const char *const refusal[LOOPCLI_TEST_WORDS] = {"20", "aa", "no", "--reader", "ben", "note"};
    ports_kfs_t files;
    loopcli_test_ask(&files);
    loopcli_test_add("{\"at\": 2, \"what\": \"yes\", \"issue\": 7, \"digest\": \"aa\"}\n");
    CHECK_EQ_I64(test, loopcli_test_do("verdict", refusal, 6), LOOPCLI_DONE);
    loopcli_test_add("{\"at\": 3, \"what\": \"pressed\", \"issue\": 7, \"digest\": \"aa\"}\n");
    CHECK_EQ_I64(test, loopcli_test_do("verdict", refusal, 6), LOOPCLI_LATE);
    loopcli_test_add("{\"at\": 4, \"what\": \"pull\", \"issue\": 7, \"pull\": 1020}\n");
    CHECK_EQ_I64(test, loopcli_test_do("verdict", refusal, 6), LOOPCLI_LATE);
    loopcli_test_add("{\"at\": 5, \"what\": \"started\", \"issue\": 7, \"run\": 30}\n");
    CHECK_EQ_I64(test, loopcli_test_do("verdict", refusal, 6), LOOPCLI_LATE);
}

static void a_locked_folder_and_broken_settings_are_refused(ctest_t *test) {
    static const char *const none[] = {""};
    loopstage_init(&loopcli_test_stage);
    loopcli_test_locked = true;
    CHECK_EQ_I64(test, loopcli_test_do("once", none, 0), LOOPCLI_LOCKED);
    CHECK_EQ_I64(test, loopcli_test_do("status", none, 0), LOOPCLI_DONE);
    loopcli_test_locked = false;
    CHECK_EQ_I64(test, loopcli_test_do("once", none, 0), LOOPCLI_DONE);
    CHECK_EQ_U64(test, loopcli_test_stage.counts.starts, 1);
    loopstage_put(&loopcli_test_stage, "conf.json", "{}");
    CHECK_EQ_I64(test, loopcli_test_do("once", none, 0), LOOPCLI_WRONG);
    loopstage_put(&loopcli_test_stage, "conf.json", "");
    CHECK_EQ_I64(test, loopcli_test_do("status", none, 0), LOOPCLI_WRONG);
}

static void one_round_waits_for_the_clearing_it_began(ctest_t *test) {
    static const char *const none[] = {""};
    loopstage_init(&loopcli_test_stage);
    loopcli_test_stage.clears_for = 9;
    for (uint32_t round = 0; round < 6 && loopcli_test_stage.counts.clears == 0; round++) {
        CHECK_EQ_I64(test, loopcli_test_do("once", none, 0), LOOPCLI_DONE);
        CHECK_EQ_I64(test, loopcli_test_stage.clearing, 0);
    }
    CHECK_EQ_U64(test, loopcli_test_stage.counts.clears, 1);
}

static void a_broken_line_in_the_journal_is_refused(ctest_t *test) {
    static const char *const none[] = {""};
    loopstage_init(&loopcli_test_stage);
    loopstage_put(&loopcli_test_stage, "journal.jsonl", "{\"at\":1,\"what\":\"asked\",\"issue\":7}\n{\"at\":1,\"wh\n");
    CHECK_EQ_I64(test, loopcli_test_do("once", none, 0), LOOPCLI_WRONG);
    CHECK_EQ_U64(test, loopcli_test_stage.steps, 0);
}

static void a_question_taken_back_takes_no_answer(ctest_t *test) {
    static const char *const refuses[LOOPCLI_TEST_WORDS] = {"20", "aa", "no", "note"};
    static const char back[] = "{\"digest\": \"aa\",\"taken_back\":true}";
    ports_kfs_t files;
    loopcli_test_ask(&files);
    loopcli_test_stage.note = "why";
    loopstage_put(&loopcli_test_stage, "journal.jsonl",
                  "{\"at\": 1, \"what\": \"started\", \"issue\": 7, \"run\": 20}\n"
                  "{\"at\": 1, \"what\": \"beside\", \"issue\": 7, \"run\": 20, \"digest\": \"aa\"}\n");
    CHECK_EQ_I64(test, loopcli_test_do("verdict", refuses, 4), LOOPCLI_DONE);
    (void)files.ops->replace(files.ctx, core_str_from_cstr("request.json"), (ports_bytes_t){back, strlen(back)}, 0600);
    CHECK_EQ_I64(test, loopcli_test_do("verdict", refuses, 4), LOOPCLI_WRONG);
}

CTEST_SUITE("loopcli", {"a_question_taken_back_takes_no_answer",
             a_question_taken_back_takes_no_answer},
            {"a_stop_says_its_words_and_go_takes_it_away", a_stop_says_its_words_and_go_takes_it_away},
            {"a_stop_has_three_kinds", a_stop_has_three_kinds},
            {"words_become_orders", words_become_orders},
            {"a_hold_is_only_for_a_ticket_that_is_known", a_hold_is_only_for_a_ticket_that_is_known},
            {"a_verdict_is_only_for_the_digest_that_was_asked", a_verdict_is_only_for_the_digest_that_was_asked},
            {"a_yes_names_its_reader_and_a_no_is_kept_beside_it", a_yes_names_its_reader_and_a_no_is_kept_beside_it},
            {"a_no_that_comes_too_late_is_told_so", a_no_that_comes_too_late_is_told_so},
            {"a_locked_folder_and_broken_settings_are_refused", a_locked_folder_and_broken_settings_are_refused},
            {"one_round_waits_for_the_clearing_it_began", one_round_waits_for_the_clearing_it_began},
            {"a_broken_line_in_the_journal_is_refused", a_broken_line_in_the_journal_is_refused})
