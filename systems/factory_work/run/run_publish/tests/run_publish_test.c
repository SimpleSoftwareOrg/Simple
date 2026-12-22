#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_publish/tests/publish_bench.h"

enum { RUN = 1000, SECOND_RUN = 2000, PULL = 77, CWD_ROOM = 64, TAIL_ROOM = 256 };

static const char patch[] = "diff --git a/README.md b/README.md\nindex 1111111111111111111111111111111111111111.."
                            "2222222222222222222222222222222222222222 100644\n--- a/README.md\n+++ b/README.md\n"
                            "@@ -1 +1 @@\n-one\n+two\n";
static const char report_text[] = "{\"checks\": [{\"command\": \"make test\", \"result\": \"passed\"}]}";
static const char message[] = "README: name the licence\n\nPart of #576.\n\n"
                              "Written by an OpenCode agent in the software factory, run 1000.\n";
static const char request[] =
    "{\"title\":\"README: name the licence\",\"head\":\"agent/576-1000-00000000\",\"base\":\"main\",\"body\":\""
    "Part of #576.\\u000a\\u000a"
    "Written by an OpenCode agent in the software factory, run 1000. No person has reviewed it yet.\\u000a\\u000a"
    "Files changed: 1 (+1, -1)\\u000a\\u000a~~~\\u000aM 1 1 README.md\\u000a~~~\\u000a\\u000a"
    "agent reports 1 checks: 1 passed, 0 failed; 0 open questions\\u000a\\u000a"
    "Reported by the agent, not verified:\\u000a\\u000a~~~\\u000apassed make test\\u000a~~~\\u000a\"}";
static const char head_line[] = "89abcdef0123456789abcdef0123456789abcdef\n";
static const char ref_line[] = "89abcdef0123456789abcdef0123456789abcdef\trefs/heads/agent/576-1000-00000000\n";
static const char message_hex[] = "abababababababababababababababababababababababababababababababab";
static const char request_hex[] = "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd";
static const char patch_hex[] = "0000000055555555555555555555555555555555555555555555555555555555";
static const char other_name[] = "89abcdef0123456789abcdef0123456789abcdef";
static const char name[] = "576-1000-00000000";

static uint32_t last_wall;

static uint64_t id_of(uint8_t step) {
    return steps_id(publish_bench_seq(), (STEPS_PUBLISH_FIRST + step) & UINT8_MAX);
}

typedef struct asked_words {
    const char *first;
    const char *second;
    const char *third;
} asked_words;

static size_t put_word(char *tail, size_t len, const char *word) {
    if (word == NULL) return len;
    memcpy(tail + len, word, strlen(word));
    return len + strlen(word) + 1u;
}

static uint32_t words_of(asked_words words) {
    return (words.first != NULL ? 1u : 0u) + (words.second != NULL ? 1u : 0u) + (words.third != NULL ? 1u : 0u);
}

static bool asked_with(uint8_t step, const char *cwd, asked_words words) {
    char tail[TAIL_ROOM] = {0};
    uint32_t count = words_of(words);
    run_wanted fixed = {0};
    size_t program = strlen(publish_programs[step]);
    size_t len = program + strlen(cwd);
    memcpy(tail, publish_programs[step], program);
    memcpy(tail + program, cwd, strlen(cwd));
    len = put_word(tail, put_word(tail, put_word(tail, len, words.first), words.second), words.third);
    if (publish_bench_kinds(RUN_WANTED) != 1u || !publish_bench_wanted(tail, len & UINT32_MAX, &fixed)) return false;
    last_wall = fixed.wall_limit_ms;
    if (fixed.run_id != id_of(step) || fixed.task_id != RUN || fixed.stream_mask != RUN_PUBLISH_STREAMS) return false;
    return fixed.program_bytes == program && fixed.cwd_bytes == strlen(cwd) && fixed.arg_count == count;
}

static bool asked(uint8_t step, const char *cwd, const char *word) {
    return asked_with(step, cwd, (asked_words){.first = word});
}

static bool asked_diff(uint8_t step, const char *cwd) {
    return asked_with(step, cwd, (asked_words){.first = publish_bench_base, .second = other_name});
}

static const char *dir_of(char *text) {
    char digits[CWD_ROOM];
    size_t len = 0;
    uint64_t seq = publish_bench_seq();
    while (seq > 0u) {
        digits[len++] = "0123456789"[seq % 10u];
        seq /= 10u;
    }
    memcpy(text, "publish/1000/", 13u);
    for (size_t index = 0; index < len; index++) text[13u + index] = digits[len - 1u - index];
    text[13u + len] = '\0';
    return text;
}

static bool order(void) {
    run_publish_wanted want;
    if (!publish_bench_open()) return false;
    want = publish_bench_order(RUN, patch);
    publish_bench_report(&want, report_text);
    return publish_bench_want(&want) == EVTEST_OK;
}

static bool kept(void) {
    if (publish_bench_stored(id_of(PUBLISH_STEP_MESSAGE), IO_STORED_OK, PUBLISH_BENCH_MESSAGE_FILL) != EVTEST_OK) return false;
    if (publish_bench_kinds(RUN_WANTED) != 0u) return false;
    return publish_bench_stored(id_of(PUBLISH_STEP_REQUEST), IO_STORED_OK, PUBLISH_BENCH_REQUEST_FILL) == EVTEST_OK;
}

static bool stored(void) {
    return kept() && publish_bench_exit(id_of(PUBLISH_STEP_SCAN), 0, 0u) == EVTEST_OK;
}

static bool said(uint8_t step, const char *text) {
    if (publish_bench_output(id_of(step), text, strlen(text)) != EVTEST_OK) return false;
    return publish_bench_exit(id_of(step), 0, 1u) == EVTEST_OK;
}

static bool same(uint8_t step) {
    if (publish_bench_same(id_of(step)) != EVTEST_OK) return false;
    return publish_bench_exit(id_of(step), 0, 1u) == EVTEST_OK;
}

static bool on_the_base(void) {
    char lines[PUBLISH_BENCH_TIP_ROOM];
    return said(PUBLISH_STEP_FETCHED, publish_bench_tip(lines, head_line, publish_bench_base));
}

static bool fetched(void) {
    if (!said(PUBLISH_STEP_REF, ref_line) || publish_bench_exit(id_of(PUBLISH_STEP_COPY), 0, 0u) != EVTEST_OK) return false;
    return publish_bench_exit(id_of(PUBLISH_STEP_FETCH), 0, 0u) == EVTEST_OK;
}

static bool there(void) {
    return fetched() && on_the_base() && same(PUBLISH_STEP_THERE);
}

static bool published(uint32_t pull) {
    run_published done = {.run_id = RUN, .issue = PUBLISH_BENCH_ISSUE, .pull = pull};
    memcpy(done.head, head_line, sizeof done.head);
    return publish_bench_has(RUN_PUBLISHED, &done, sizeof done) && publish_bench_kinds(RUN_WANTED) == 0u;
}

static bool until_apply(void) {
    if (!order() || !stored()) return false;
    for (uint8_t step = PUBLISH_STEP_REF; step < PUBLISH_STEP_APPLY; step++) {
        if (publish_bench_exit(id_of(step), 0, 0u) != EVTEST_OK) return false;
    }
    return true;
}

static bool until_push(void) {
    if (!order() || !stored() || publish_bench_exit(id_of(PUBLISH_STEP_REF), 0, 0u) != EVTEST_OK) return false;
    for (uint8_t step = PUBLISH_STEP_COPY; step < PUBLISH_STEP_HEAD; step++) {
        if (publish_bench_exit(id_of(step), 0, 0u) != EVTEST_OK) return false;
    }
    return said(PUBLISH_STEP_HEAD, head_line) && same(PUBLISH_STEP_DIFF);
}

static void t_the_texts_are_stored_first(ctest_t *test) {
    CHECK(test, order());
    CHECK_EQ_U64(test, publish_bench_kinds(RUN_IO_BLOB_PART), 2u);
    CHECK_EQ_U64(test, publish_bench_kinds(RUN_IO_BLOB_CLOSE), 2u);
    CHECK_EQ_U64(test, publish_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, publish_bench_part(message, sizeof message - 1u));
    CHECK(test, publish_bench_part(request, sizeof request - 1u));
    CHECK(test, kept());
    CHECK(test, asked_with(PUBLISH_STEP_SCAN, "mirror", (asked_words){.first = message_hex, .second = request_hex, .third = patch_hex}));
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_SCAN), 0, 0u), EVTEST_OK);
    CHECK(test, asked(PUBLISH_STEP_REF, "mirror", name));
}

static void t_a_new_branch_takes_every_step(ctest_t *test) {
    char cwd[CWD_ROOM];
    CHECK(test, order() && stored());
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_REF), 0, 0u), EVTEST_OK);
    CHECK(test, asked(PUBLISH_STEP_COPY, dir_of(cwd), NULL));
    CHECK_EQ_U64(test, last_wall, RUN_PUBLISH_LONG_WALL_MS);
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_COPY), 0, 0u), EVTEST_OK);
    CHECK(test, asked(PUBLISH_STEP_SWITCH, cwd, publish_bench_base));
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_SWITCH), 0, 0u), EVTEST_OK);
    CHECK(test, asked(PUBLISH_STEP_APPLY, cwd, patch_hex));
}

static void t_the_commit_is_pushed(ctest_t *test) {
    char cwd[CWD_ROOM];
    CHECK(test, until_apply());
    (void)dir_of(cwd);
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_APPLY), 0, 0u), EVTEST_OK);
    CHECK(test, asked(PUBLISH_STEP_COMMIT, cwd, message_hex));
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_COMMIT), 0, 0u), EVTEST_OK);
    CHECK(test, asked(PUBLISH_STEP_HEAD, cwd, NULL));
    CHECK(test, said(PUBLISH_STEP_HEAD, head_line));
    CHECK(test, asked_diff(PUBLISH_STEP_DIFF, cwd));
    CHECK(test, same(PUBLISH_STEP_DIFF));
    CHECK(test, asked(PUBLISH_STEP_PUSH, cwd, name));
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_PUSH), 0, 0u), EVTEST_OK);
    CHECK(test, asked(PUBLISH_STEP_FIND, "gh", name));
}

static void t_the_pull_request_is_made_once(ctest_t *test) {
    CHECK(test, until_push());
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_PUSH), 0, 0u), EVTEST_OK);
    CHECK(test, said(PUBLISH_STEP_FIND, "0\n"));
    CHECK(test, asked(PUBLISH_STEP_MAKE, "gh", request_hex));
    CHECK(test, said(PUBLISH_STEP_MAKE, "77\n"));
    CHECK(test, published(PULL));
    CHECK_EQ_U64(test, publish_bench_kinds(RUN_REFUSED), 0u);
    CHECK_EQ_U64(test, publish_bench_table()->slots[0].state, RUN_PUBLISH_SLOT_DONE);
}

static void t_a_known_pull_request_is_kept(ctest_t *test) {
    CHECK(test, until_push());
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_PUSH), 0, 0u), EVTEST_OK);
    CHECK(test, said(PUBLISH_STEP_FIND, "77\n"));
    CHECK(test, published(PULL));
}

static void t_a_known_branch_is_fetched(ctest_t *test) {
    char cwd[CWD_ROOM];
    CHECK(test, order() && stored());
    CHECK(test, said(PUBLISH_STEP_REF, ref_line));
    CHECK(test, asked(PUBLISH_STEP_COPY, dir_of(cwd), NULL));
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_COPY), 0, 0u), EVTEST_OK);
    CHECK(test, asked(PUBLISH_STEP_FETCH, cwd, name));
    CHECK_EQ_U64(test, last_wall, RUN_PUBLISH_LONG_WALL_MS);
}

static void t_a_known_branch_is_compared(ctest_t *test) {
    char cwd[CWD_ROOM];
    CHECK(test, order() && stored() && fetched());
    CHECK(test, asked(PUBLISH_STEP_FETCHED, dir_of(cwd), NULL));
    CHECK(test, on_the_base());
    CHECK(test, asked_diff(PUBLISH_STEP_THERE, cwd));
    CHECK(test, same(PUBLISH_STEP_THERE));
    CHECK(test, asked(PUBLISH_STEP_FIND, "gh", name));
}

static void t_a_known_branch_is_not_pushed_again(ctest_t *test) {
    CHECK(test, order() && stored());
    CHECK(test, there());
    CHECK(test, asked(PUBLISH_STEP_FIND, "gh", name));
    CHECK(test, said(PUBLISH_STEP_FIND, "0\n"));
    CHECK(test, asked(PUBLISH_STEP_MAKE, "gh", request_hex));
    CHECK(test, said(PUBLISH_STEP_MAKE, "77\n"));
    CHECK(test, published(PULL));
}

static void t_a_restart_after_the_push_makes_one_request(ctest_t *test) {
    run_publish_failed failed = {.run_id = RUN, .step = PUBLISH_STEP_PUSH, .reason = RUN_WHY_ENDED};
    run_publish_wanted again;
    CHECK(test, until_push());
    CHECK_EQ_I64(test, publish_bench_restart(), EVTEST_OK);
    CHECK(test, publish_bench_has(RUN_PUBLISH_FAILED, &failed, sizeof failed));
    again = publish_bench_order(RUN, patch);
    memcpy(again.patch, publish_bench_table()->slots[0].patch, sizeof again.patch);
    CHECK_EQ_I64(test, publish_bench_want(&again), EVTEST_OK);
    CHECK_EQ_U64(test, publish_bench_table()->claims, 2u);
    CHECK(test, stored());
    CHECK(test, there());
    CHECK(test, asked(PUBLISH_STEP_FIND, "gh", name));
    CHECK(test, said(PUBLISH_STEP_FIND, "77\n"));
    CHECK(test, published(PULL));
}

static void t_two_at_once_and_a_third_is_refused(ctest_t *test) {
    run_publish_failed full = {.run_id = 3000u, .step = 0u, .reason = RUN_WHY_FULL};
    run_publish_failed taken = {.run_id = RUN, .step = 0u, .reason = RUN_WHY_TAKEN};
    run_publish_wanted want;
    CHECK(test, order());
    want = publish_bench_order(SECOND_RUN, patch);
    CHECK_EQ_I64(test, publish_bench_want(&want), EVTEST_OK);
    CHECK_EQ_U64(test, publish_bench_kinds(RUN_IO_BLOB_PART), 2u);
    want.run_id = 3000u;
    CHECK_EQ_I64(test, publish_bench_want(&want), EVTEST_OK);
    CHECK(test, publish_bench_has(RUN_PUBLISH_FAILED, &full, sizeof full));
    want.run_id = RUN;
    CHECK_EQ_I64(test, publish_bench_want(&want), EVTEST_OK);
    CHECK(test, publish_bench_has(RUN_PUBLISH_FAILED, &taken, sizeof taken));
    CHECK_EQ_U64(test, publish_bench_table()->refused, 2u);
    CHECK(test, stored());
    CHECK(test, asked(PUBLISH_STEP_REF, "mirror", name));
}

CTEST_SUITE("run_publish",
            {"the_texts_are_stored_first", t_the_texts_are_stored_first},
            {"a_new_branch_takes_every_step", t_a_new_branch_takes_every_step},
            {"the_commit_is_pushed", t_the_commit_is_pushed},
            {"the_pull_request_is_made_once", t_the_pull_request_is_made_once},
            {"a_known_pull_request_is_kept", t_a_known_pull_request_is_kept},
            {"a_known_branch_is_fetched", t_a_known_branch_is_fetched},
            {"a_known_branch_is_compared", t_a_known_branch_is_compared},
            {"a_known_branch_is_not_pushed_again", t_a_known_branch_is_not_pushed_again},
            {"a_restart_after_the_push_makes_one_request", t_a_restart_after_the_push_makes_one_request},
            {"two_at_once_and_a_third_is_refused", t_two_at_once_and_a_third_is_refused})
