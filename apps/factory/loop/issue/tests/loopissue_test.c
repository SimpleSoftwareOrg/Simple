#include <string.h>

#include "apps/factory/loop/issue/loopgithub.h"
#include "apps/factory/loop/issue/loopissue.h"
#include "apps/factory/loop/read/looptext.h"
#include "ctest/ctest.h"

enum { LOOPISSUE_TEST_ARENA = 1048576, LOOPISSUE_TEST_WHY = 256, LOOPISSUE_TEST_TEXT = 4096 };

typedef struct loopissue_test_row {
    const char *text;
    uint64_t first;
    uint64_t second;
    uint32_t count;
} loopissue_test_row;

static _Alignas(64) unsigned char loopissue_test_memory[LOOPISSUE_TEST_ARENA];
static loopissue_needs loopissue_test_needs;
static loopconf loopissue_test_conf;
static loopissue loopissue_test_issue;
static loopissue_pulls loopissue_test_pulls;
static loopgithub_pull loopissue_test_pull;
static char loopissue_test_text[LOOPISSUE_TEST_TEXT];
static char loopissue_test_why[LOOPISSUE_TEST_WHY];

static const char loopissue_test_settings[] =
    "{\"factory_call\":\"f\",\"factory_dir\":\"d\",\"blobs\":\"b\",\"gh\":\"g\",\"repo\":\"o/r\",\"label\":\"in progress\","
    "\"required\":\"ci green\",\"disk\":\"/\",\"work\":\"w\",\"mirror\":\"m\",\"guard\":\"u\",\"guard_list\":\"l\",\"since\":5,"
    "\"minutes\":5,\"runs_at_once\":1,\"starts_a_day\":50,\"open_at_once\":4,\"tries\":3,\"reruns\":1,\"disk_floor_gb\":0,"
    "\"memory_floor_gb\":0,\"pause\":0,\"pull_pause\":0,\"authors\":[\"owner\"],\"never_labels\":[\"decision\"],"
    "\"judges\":[\".github\",\"gate\",\"budgets.json\"],\"a new key\":1}";

static void loopissue_test_arena(core_arena_t *arena) {
    (void)core_arena_init(arena, loopissue_test_memory, sizeof loopissue_test_memory);
}

static const char *loopissue_test_fit(const char *text, loopissue_fit *fit) {
    core_arena_t arena;
    core_buf_t why;
    loopissue_test_arena(&arena);
    (void)core_buf_init(&why, loopissue_test_why, sizeof loopissue_test_why);
    *fit = LOOPISSUE_NEVER;
    if (!loopconf_read(&arena, core_str_from_cstr(loopissue_test_settings), &loopissue_test_conf)) return "no settings";
    if (!loopgithub_read_issue(&arena, core_str_from_cstr(text), &loopissue_test_issue)) return "no issue";
    *fit = loopissue_judge(&loopissue_test_issue, &loopissue_test_conf, false, &why);
    return loopissue_test_why;
}

static void the_order_in_a_sentence_is_read(ctest_t *test) {
    static const loopissue_test_row rows[] = {
        {"**Order.** After #1700. Until then use #5.", 1700, 0, 1},
        {"**Order.** After #1700, beside #1718.", 1700, 0, 1},
        {"**Order.** Nothing before it. The theme #1728 loads it later.", 0, 0, 0},
        {"**Order.** After #1700 and #1706. A picture needs #1157; nothing here waits for it.", 1700, 1706, 2},
        {"**Order.** After #1717, which has the names of #4.", 1717, 0, 1},
        {"**Order**\n- After #3\n- can wait for #4", 3, 0, 1},
        {"**Order.** After #1700. Its colours get better with #1728 but do not wait for it.", 1700, 0, 1},
        {"Text after #9", 0, 0, 0},
        {"## Depends on\r\nfirst #8\r\nthen #9\r\n## Goal\r\n#10", 8, 9, 2},
        {"**Order.** Hereafter #6. After v1.2 of #11", 11, 0, 1},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        loopissue_read_needs(core_str_from_cstr(rows[index].text), core_str_from_cstr("o/r"), &loopissue_test_needs);
        CHECK_EQ_U64(test, loopissue_test_needs.count, rows[index].count);
        if (rows[index].count > 0) CHECK_EQ_U64(test, loopissue_test_needs.need[0].number, rows[index].first);
        if (rows[index].count > 1) CHECK_EQ_U64(test, loopissue_test_needs.need[1].number, rows[index].second);
        if (rows[index].count > 0) CHECK(test, looptext_is(loopissue_test_needs.need[0].repo, "o/r"));
    }
}

static void another_repository_is_named(ctest_t *test) {
    const loopissue_need *need = loopissue_test_needs.need;
    loopissue_read_needs(core_str_from_cstr("**Order.** Last of the dock: after #1393, #1720 and a/B#1054 (the lines)."),
                         core_str_from_cstr("o/r"), &loopissue_test_needs);
    CHECK_EQ_U64(test, loopissue_test_needs.count, 3);
    CHECK_EQ_U64(test, need[0].number, 1393);
    CHECK_EQ_U64(test, need[1].number, 1720);
    CHECK_EQ_U64(test, need[2].number, 1054);
    CHECK(test, looptext_is(need[1].repo, "o/r") && looptext_is(need[2].repo, "a/B"));
}

static void a_judge_is_named_as_a_path(ctest_t *test) {
    core_arena_t arena;
    const loopconf_words *judges = &loopissue_test_conf.judges;
    loopissue_test_arena(&arena);
    CHECK(test, loopconf_read(&arena, core_str_from_cstr(loopissue_test_settings), &loopissue_test_conf));
    CHECK(test, !loopissue_names_judge(core_str_from_cstr("navigate/x and the gate is green"), judges));
    CHECK(test, loopissue_names_judge(core_str_from_cstr("`gate/a.c`"), judges));
    CHECK(test, loopissue_names_judge(core_str_from_cstr(".github/ci"), judges));
    CHECK(test, !loopissue_names_judge(core_str_from_cstr("tools/gate/x"), judges));
    CHECK(test, loopissue_names_judge(core_str_from_cstr("raise `budgets.json`"), judges));
    CHECK(test, !loopissue_names_judge(core_str_from_cstr("budgets.jsonl"), judges));
}

static const char *loopissue_test_issue_text(const char *state, const char *label, const char *author, const char *body) {
    core_buf_t into;
    (void)core_buf_init(&into, loopissue_test_text, sizeof loopissue_test_text);
    looptext_put(&into, "{\"number\":7,\"state\":\"");
    looptext_put(&into, state);
    looptext_put(&into, "\",\"labels\":[{\"name\":\"");
    looptext_put(&into, label);
    looptext_put(&into, "\"}],\"author\":{\"login\":\"");
    looptext_put(&into, author);
    looptext_put(&into, "\"},\"title\":\"A\",\"body\":\"");
    looptext_put(&into, body);
    looptext_put(&into, "\"}");
    return core_buf_cstr(&into);
}

static void an_issue_fits_or_says_why(ctest_t *test) {
    static const struct {
        const char *state;
        const char *label;
        const char *author;
        const char *body;
        const char *why;
        loopissue_fit fit;
    } rows[] = {
        {"OPEN", "bug", "owner", "## Done when\\n- [ ] it works\\n", "", LOOPISSUE_FITS},
        {"CLOSED", "bug", "owner", "## Done when\\n- [ ] it works\\n", "it is closed", LOOPISSUE_NEVER},
        {"OPEN", "bug", "guest", "## Done when\\n- [ ] it works\\n", "written by somebody else", LOOPISSUE_NEVER},
        {"OPEN", "In Progress", "owner", "## Done when\\n- [ ] x\\n", "another session works on it", LOOPISSUE_LATER},
        {"OPEN", "Decision", "owner", "## Done when\\n- [ ] x\\n", "it has the label decision", LOOPISSUE_NEVER},
        {"OPEN", "bug", "owner", "Goal", "no Done-when list", LOOPISSUE_NEVER},
        {"OPEN", "bug", "owner", "## Scope\\n`gate/a.c`\\n## Done when\\n- [ ] x\\n",
         "it asks for a change of a judge", LOOPISSUE_NEVER},
        {"OPEN", "bug", "owner", "`gate/a.c` stays\\n## Done when\\n- [ ] x\\n", "", LOOPISSUE_FITS},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        loopissue_fit fit = LOOPISSUE_FITS;
        const char *text = loopissue_test_issue_text(rows[index].state, rows[index].label, rows[index].author, rows[index].body);
        CHECK_EQ_STR(test, loopissue_test_fit(text, &fit), rows[index].why);
        CHECK_EQ_I64(test, fit, rows[index].fit);
    }
}

static const char *loopissue_test_pulls_say(const char *body, const char *pulls) {
    core_arena_t arena;
    core_buf_t why;
    loopissue_test_arena(&arena);
    loopissue_test_issue = (loopissue){.number = 7, .body = core_str_from_cstr(body)};
    (void)core_buf_init(&why, loopissue_test_why, sizeof loopissue_test_why);
    if (!loopgithub_read_pulls(&arena, core_str_from_cstr(pulls), &loopissue_test_pulls)) return "not read";
    return loopissue_waits_for_pull(&loopissue_test_issue, &loopissue_test_pulls, &why) != NULL ? loopissue_test_why : "free";
}

static void an_open_pull_request_waits(ctest_t *test) {
    static const char named[] = "[{\"number\":3,\"isDraft\":true,\"body\":\"Part of #7.\",\"files\":[]}]";
    static const char longer[] = "[{\"number\":3,\"isDraft\":false,\"body\":\"Closes #77\",\"files\":null}]";
    static const char touches[] =
        "[{\"number\":4,\"isDraft\":false,\"body\":null,\"files\":[{\"path\":\"lib/z.c\"},{\"path\":\"lib/a.c\"},{\"path\":\"docs/a.md\"}]}]";
    CHECK_EQ_STR(test, loopissue_test_pulls_say("", named), "pull request #3 is open for it");
    CHECK_EQ_STR(test, loopissue_test_pulls_say("", longer), "free");
    CHECK_EQ_STR(test, loopissue_test_pulls_say("see `lib/z.c` and `lib/a.c`", touches), "pull request #4 changes lib/a.c");
    CHECK_EQ_STR(test, loopissue_test_pulls_say("see `docs/a.md`", touches), "free");
    CHECK_EQ_STR(test, loopissue_test_pulls_say("", "{}"), "not read");
}

static bool loopissue_test_read_pull(const char *checks) {
    core_arena_t arena;
    core_buf_t into;
    loopissue_test_arena(&arena);
    (void)core_buf_init(&into, loopissue_test_text, sizeof loopissue_test_text);
    looptext_put(&into, "{\"data\":{\"repository\":{\"pullRequest\":{\"id\":\"p\",\"state\":\"OPEN\",\"headRefOid\":\"h\",");
    looptext_put(&into, "\"mergeable\":\"MERGEABLE\",\"isInMergeQueue\":false,\"commits\":{\"nodes\":[{\"commit\":{\"tree\":{\"oid\":\"t\"},");
    looptext_put(&into, "\"parents\":{\"nodes\":[{\"oid\":\"b\"}]},\"statusCheckRollup\":");
    looptext_put(&into, checks);
    looptext_put(&into, "}}]}}}}}");
    return loopgithub_read_pull(&arena, core_buf_str(&into), core_str_from_cstr("ci green"), &loopissue_test_pull);
}

static void a_green_required_check_is_green(ctest_t *test) {
    const loopgithub_pull *pull = &loopissue_test_pull;
    CHECK(test, loopissue_test_read_pull("{\"contexts\":{\"nodes\":[{\"name\":\"ci green\",\"status\":\"COMPLETED\",\"conclusion\":\"SUCCESS\"}]}}"));
    CHECK(test, pull->green);
    CHECK(test, !pull->red);
    CHECK_EQ_U64(test, pull->runs, 0);
    CHECK(test, looptext_is(pull->tree, "t"));
    CHECK_EQ_U64(test, pull->parents, 1);
    CHECK(test, looptext_is(pull->parent[0], "b"));
}

static void a_red_required_check_names_its_runs(ctest_t *test) {
    static const char checks[] =
        "{\"contexts\":{\"nodes\":[{},"
        "{\"name\":\"z\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\",\"checkSuite\":{\"workflowRun\":{\"databaseId\":5}}},"
        "{\"name\":\"ci green\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\",\"checkSuite\":{\"workflowRun\":{\"databaseId\":5}}}]}}";
    const loopgithub_pull *pull = &loopissue_test_pull;
    CHECK(test, loopissue_test_read_pull(checks));
    CHECK(test, !pull->green);
    CHECK(test, pull->red);
    CHECK_EQ_U64(test, pull->runs, 1);
    CHECK_EQ_U64(test, pull->bads, 2);
    CHECK(test, looptext_is(pull->bad[0], "ci green"));
}

static void loopissue_test_job(ctest_t *test, const char *checks, int64_t job, const char *failed) {
    static char text[1024];
    core_buf_t into;
    (void)core_buf_init(&into, text, sizeof text);
    looptext_put(&into, "{\"contexts\":{\"nodes\":[");
    looptext_put(&into, checks);
    looptext_put(&into, "]}}");
    CHECK(test, loopissue_test_read_pull(core_buf_cstr(&into)));
    CHECK_EQ_I64(test, loopissue_test_pull.job, job);
    if (failed != NULL) CHECK(test, looptext_is(loopissue_test_pull.failed, failed));
}

static void the_first_failed_job_is_the_one_to_show(ctest_t *test) {
    static const char whole[] = "{\"databaseId\":9,\"name\":\"ci green\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\"}";
    static const char many[] =
        "{\"databaseId\":9,\"name\":\"ci green\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\"},"
        "{\"databaseId\":4,\"name\":\"tests\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\"},"
        "{\"databaseId\":5,\"name\":\"build\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\"},"
        "{\"databaseId\":6,\"name\":\"a\",\"status\":\"COMPLETED\",\"conclusion\":\"CANCELLED\"},"
        "{\"databaseId\":7,\"name\":\"b\",\"status\":\"COMPLETED\",\"conclusion\":\"SUCCESS\"}";
    static const char ended[] =
        "{\"databaseId\":6,\"name\":\"tests\",\"status\":\"COMPLETED\",\"conclusion\":\"TIMED_OUT\"},"
        "{\"databaseId\":9,\"name\":\"ci green\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\"}";
    static const char later[] =
        "{\"databaseId\":4,\"name\":\"tests\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\"},"
        "{\"databaseId\":9,\"name\":\"ci green\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\"}";
    static const char sooner[] =
        "{\"databaseId\":9,\"name\":\"ci green\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\"},"
        "{\"databaseId\":4,\"name\":\"tests\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\"}";
    static const char sorted[] =
        "{\"databaseId\":5,\"name\":\"build\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\"},"
        "{\"databaseId\":4,\"name\":\"tests\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\"}";
    static const char nameless[] = "{\"name\":\"ci green\",\"status\":\"COMPLETED\",\"conclusion\":\"FAILURE\"}";
    loopissue_test_job(test, whole, 9, "ci green");
    loopissue_test_job(test, many, 5, "build");
    loopissue_test_job(test, later, 4, "tests");
    loopissue_test_job(test, sooner, 4, "tests");
    loopissue_test_job(test, sorted, 5, "build");
    loopissue_test_job(test, ended, 0, NULL);
    loopissue_test_job(test, nameless, 0, NULL);
}

static const char *loopissue_test_log(core_str_t log, size_t most) {
    static char text[2048];
    core_buf_t into;
    (void)core_buf_init(&into, text, sizeof text);
    loopgithub_put_log(log, most, &into);
    return core_buf_cstr(&into);
}

static void a_log_is_shown_without_its_frame(ctest_t *test) {
    static const char log[] =
        "job\tstep\t2026-05-01T12:00:00.1234567Z ##[group]Run it\r\n"
        "job\tstep\t2026-05-01T12:00:00.1234567Z \x1b[31;1mwrong\x1b[0m\tvalue\n"
        "job\tstep\t2026-05-01T12:00:00.1234567Z \n"
        "a line with no frame \xe2\x9c\x93\n"
        "bad \xff byte\n"
        "zero \0 byte\n"
        "last";
    const core_str_t text = {log, sizeof log - 1u};
    CHECK_EQ_STR(test, loopissue_test_log(text, 2000), "> wrong value\n> a line with no frame \xe2\x9c\x93\n> bad   byte\n> zero   byte\n> last\n");
    CHECK_EQ_STR(test, loopissue_test_log(text, 21), "> zero   byte\n> last\n");
    CHECK_EQ_STR(test, loopissue_test_log(text, 20), "> last\n");
    CHECK_EQ_STR(test, loopissue_test_log(text, 6), "");
    CHECK_EQ_STR(test, loopissue_test_log((core_str_t){NULL, 0}, 20), "");
}

static void a_long_line_of_a_log_is_cut(ctest_t *test) {
    enum { MOST = 300, LONG = 700 };
    static char log[LONG + 1];
    memset(log, 'x', LONG);
    log[LONG - 1] = '\n';
    CHECK_EQ_U64(test, strlen(loopissue_test_log(core_str_from_cstr(log), 2000)), MOST + 3);
    CHECK_EQ_U64(test, strlen(loopissue_test_log(core_str_from_cstr(log), MOST + 3)), MOST + 3);
    CHECK_EQ_U64(test, strlen(loopissue_test_log(core_str_from_cstr(log), MOST + 2)), 0);
}

static void no_check_is_neither(ctest_t *test) {
    CHECK(test, loopissue_test_read_pull("null"));
    CHECK(test, !loopissue_test_pull.green);
    CHECK(test, !loopissue_test_pull.red);
    CHECK(test, !loopissue_test_read_pull("7}"));
}

static void a_done_when_list_has_an_item(ctest_t *test) {
    CHECK(test, loopissue_has_done_list(core_str_from_cstr("## Done when\r\n\r\n- [ ] x\r\n")));
    CHECK(test, loopissue_has_done_list(core_str_from_cstr("**Done when:**\n- x\n")));
    CHECK(test, !loopissue_has_done_list(core_str_from_cstr("## Done when\n- [x] x\n")));
    CHECK(test, !loopissue_has_done_list(core_str_from_cstr("Done when:\nword\n\n- x\n")));
    CHECK(test, !loopissue_has_done_list(core_str_from_cstr("## Done when\n## Next\n- x\n")));
    CHECK(test, !loopissue_has_done_list(core_str_from_cstr("- x\n")));
}

static bool loopissue_test_decides(const char *comment) {
    return loopissue_is_decision(core_str_from_cstr(comment));
}

static void a_decision_is_marked_in_the_first_line(ctest_t *test) {
    CHECK(test, loopissue_test_decides("Done when (decision)\n- [ ] it is blue"));
    CHECK(test, loopissue_test_decides("\n  **Decision:** blue"));
    CHECK(test, loopissue_test_decides("CORRECTION"));
    CHECK(test, loopissue_test_decides("Two more (Conditions) for it"));
    CHECK(test, loopissue_test_decides("\xe2\x9c\x85 Decision: blue"));
}

static void other_comments_are_no_decision(ctest_t *test) {
    CHECK(test, !loopissue_test_decides("I wonder about a decision"));
    CHECK(test, !loopissue_test_decides("Decisions are hard"));
    CHECK(test, !loopissue_test_decides("a line\nDecision: blue"));
    CHECK(test, !loopissue_test_decides("\xd0\xb6 Decision"));
    CHECK(test, !loopissue_test_decides("Blue (decision"));
    CHECK(test, !loopissue_test_decides(""));
}

static void only_decisions_of_the_own_account_reach_the_reader(ctest_t *test) {
    static const char text[] =
        "{\"number\":7,\"state\":\"OPEN\",\"labels\":[],\"author\":{\"login\":\"owner\"},\"title\":\"A\",\"body\":\"B\",\"comments\":["
        "{\"author\":{\"login\":\"owner\"},\"body\":\"Decision: blue\"},{\"author\":{\"login\":\"other\"},\"body\":\"Decision: red\"},"
        "{\"author\":null,\"body\":\"Decision: green\"},{\"author\":{\"login\":\"owner\"},\"body\":\"I wonder\"}]}";
    static _Alignas(64) unsigned char memory[65536];
    static loopissue issue;
    static loopconf conf;
    char written[256];
    core_arena_t arena;
    core_buf_t into;
    (void)core_arena_init(&arena, memory, sizeof memory);
    (void)core_buf_init(&into, written, sizeof written);
    CHECK(test, loopgithub_read_issue(&arena, core_str_from_cstr(text), &issue));
    loopissue_put_text(&issue, &conf, &into);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "# A\n\nB\n");
    conf.authors.word[0] = core_str_from_cstr("owner");
    conf.authors.count = 1;
    (void)core_buf_init(&into, written, sizeof written);
    loopissue_put_text(&issue, &conf, &into);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "# A\n\nB\n\n---\nA later comment of the same account:\n\nDecision: blue\n");
}

static const char *loopissue_test_beside(const char *body, bool has_patch, const char *text) {
    const loopissue_neighbour one[] = {{.issue = 7, .has_patch = has_patch, .text = core_str_from_cstr(text)},
                                       {.issue = 9, .has_patch = has_patch, .text = core_str_from_cstr(text)}};
    const loopissue_neighbours neighbours = {one, sizeof one / sizeof one[0]};
    core_buf_t why;
    loopissue_test_issue = (loopissue){.number = 7, .body = core_str_from_cstr(body)};
    (void)core_buf_init(&why, loopissue_test_why, sizeof loopissue_test_why);
    return loopissue_waits_for_neighbour(&loopissue_test_issue, &neighbours, &why) != NULL ? loopissue_test_why : "free";
}

static const char *loopissue_test_done(const char *body, size_t most) {
    static char text[1024];
    core_buf_t into;
    (void)core_buf_init(&into, text, sizeof text);
    loopissue_put_done(core_str_from_cstr(body), most, &into);
    return core_buf_cstr(&into);
}

static void the_points_of_an_issue_are_quoted(ctest_t *test) {
    enum { MOST = 60 };
    CHECK_EQ_STR(test, loopissue_test_done("a\n## Done when\n\n- [ ] one\n\n- [ ] two  \n## Later\n- no\n", 1000), "> - [ ] one\n> - [ ] two\n");
    CHECK_EQ_STR(test, loopissue_test_done("Done when:\n- one\n- two\n\n- no\n", 1000), "> - one\n> - two\n");
    CHECK_EQ_STR(test, loopissue_test_done("Done when:\n- one\n- two, longer than the room\n- 3\n", MOST),
                 "> - one\n> (the other points stand in the issue)\n");
    CHECK_EQ_STR(test, loopissue_test_done("- one\n", 1000), "");
}

static const char *loopissue_test_quoted(const char *words, size_t most) {
    static char text[LOOPISSUE_TEST_TEXT];
    core_buf_t into;
    (void)core_buf_init(&into, text, sizeof text);
    loopissue_put_quoted(core_str_from_cstr(words), most, &into);
    return core_buf_cstr(&into);
}

static void words_are_quoted_and_cut(ctest_t *test) {
    enum { MOST = 60 };
    CHECK_EQ_STR(test, loopissue_test_quoted("one\n\n two  \n", MOST), "> one\n>  two\n");
    CHECK_EQ_STR(test, loopissue_test_quoted("a line that is far longer than its room is, and so it is cut", MOST),
                 "> a line that is far long\n> (more was said, it is cut here)\n");
    CHECK_EQ_STR(test, loopissue_test_quoted("", MOST), "");
    CHECK_EQ_STR(test, loopissue_test_quoted("the names of all\none of them\ntwo of them\nthree\nFAIL x\n", MOST),
                 "> the names of a\n> (more was said, it is cut here)\n> FAIL x\n");
}

static void a_neighbour_with_the_same_file_waits(ctest_t *test) {
    static const char patch[] = "diff --git a/lib/old.c b/lib/new.c\n@@ -1 +1 @@\n+diff --git a/lib/z.c b/lib/z.c\n";
    CHECK_EQ_STR(test, loopissue_test_beside("see `lib/z.c` and `lib/a.c`", false, "`lib/a.c`, `lib/z.c`"), "the run of #9 has to do with lib/a.c");
    CHECK_EQ_STR(test, loopissue_test_beside("see `lib/z.c`", false, "lib/z.c and `lib/zz.c`"), "free");
    CHECK_EQ_STR(test, loopissue_test_beside("see `docs/a.md` and `lib/README.md`", false, "`docs/a.md` `lib/README.md`"), "free");
    CHECK_EQ_STR(test, loopissue_test_beside("see `lib/old.c`", true, patch), "the patch of #9 has to do with lib/old.c");
    CHECK_EQ_STR(test, loopissue_test_beside("see `lib/new.c`", true, patch), "the patch of #9 has to do with lib/new.c");
    CHECK_EQ_STR(test, loopissue_test_beside("see `lib/z.c`", true, patch), "free");
    CHECK_EQ_STR(test, loopissue_test_beside("see `b/new.c`", true, patch), "free");
}

static void a_missing_limit_for_the_reading_is_the_other_one(ctest_t *test) {
    enum { OPEN = 4, UNREAD = 2 };
    static char text[LOOPISSUE_TEST_TEXT];
    core_arena_t arena;
    core_buf_t into;
    loopissue_test_arena(&arena);
    CHECK(test, loopconf_read(&arena, core_str_from_cstr(loopissue_test_settings), &loopissue_test_conf));
    CHECK_EQ_I64(test, loopissue_test_conf.unread_at_once, OPEN);
    (void)core_buf_init(&into, text, sizeof text);
    looptext_put(&into, "{\"unread_at_once\":2,");
    looptext_put(&into, loopissue_test_settings + 1);
    CHECK(test, loopconf_read(&arena, core_buf_str(&into), &loopissue_test_conf));
    CHECK_EQ_I64(test, loopissue_test_conf.unread_at_once, UNREAD);
}

static bool loopissue_test_reads(const char *settings) {
    static char text[LOOPISSUE_TEST_TEXT];
    core_arena_t arena;
    core_buf_t into;
    loopissue_test_arena(&arena);
    (void)core_buf_init(&into, text, sizeof text);
    looptext_put(&into, settings);
    looptext_put(&into, loopissue_test_settings + 1);
    return loopconf_read(&arena, core_buf_str(&into), &loopissue_test_conf);
}

static void checks_without_docker_are_refused(ctest_t *test) {
    CHECK(test, loopissue_test_reads("{\"docker\":\"d\",\"check_image\":\"i\",\"check_tools\":\"t\",\"gate_mirror\":\"g\","));
    CHECK(test, !loopissue_test_reads("{\"check_image\":\"i\",\"check_tools\":\"t\",\"gate_mirror\":\"g\","));
    CHECK(test, !loopissue_test_reads("{\"docker\":\"\",\"check_image\":\"i\",\"check_tools\":\"t\",\"gate_mirror\":\"g\","));
}

CTEST_SUITE("loopissue", {"checks_without_docker_are_refused", checks_without_docker_are_refused},
            {"the_order_in_a_sentence_is_read", the_order_in_a_sentence_is_read},
            {"another_repository_is_named", another_repository_is_named}, {"a_judge_is_named_as_a_path", a_judge_is_named_as_a_path},
            {"an_issue_fits_or_says_why", an_issue_fits_or_says_why}, {"an_open_pull_request_waits", an_open_pull_request_waits},
            {"a_green_required_check_is_green", a_green_required_check_is_green},
            {"a_red_required_check_names_its_runs", a_red_required_check_names_its_runs}, {"no_check_is_neither", no_check_is_neither},
            {"the_first_failed_job_is_the_one_to_show", the_first_failed_job_is_the_one_to_show},
            {"a_log_is_shown_without_its_frame", a_log_is_shown_without_its_frame},
            {"a_long_line_of_a_log_is_cut", a_long_line_of_a_log_is_cut},
            {"a_done_when_list_has_an_item", a_done_when_list_has_an_item},
            {"a_decision_is_marked_in_the_first_line", a_decision_is_marked_in_the_first_line},
            {"other_comments_are_no_decision", other_comments_are_no_decision},
            {"only_decisions_of_the_own_account_reach_the_reader", only_decisions_of_the_own_account_reach_the_reader},
            {"the_points_of_an_issue_are_quoted", the_points_of_an_issue_are_quoted},
            {"words_are_quoted_and_cut", words_are_quoted_and_cut},
            {"a_neighbour_with_the_same_file_waits", a_neighbour_with_the_same_file_waits},
            {"a_missing_limit_for_the_reading_is_the_other_one", a_missing_limit_for_the_reading_is_the_other_one})
