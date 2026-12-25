#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/gitrun/tests/gitrun_kit.h"

enum { WORDS_CAP = 8192 };

static gitrun_kit words_kit;
static gitrun words_git;
static char expected_words[WORDS_CAP];
static char actual_words[WORDS_CAP];
static char message_bytes[GITRUN_MESSAGE_BYTES];
static char message_read[GITRUN_MESSAGE_BYTES + 16];
static char path_slot[GITRUN_KIT_PATH];

static void record_first_half(gitrun_kit_buf *target) {
    gitrun_id out_id;
    bool before = false;
    gitrun_kit_add_common_words(target);
    (void)gitrun_kit_append_line(target, "rev-parse");
    (void)gitrun_kit_append_line(target, "--verify");
    (void)gitrun_kit_append_line(target, "--quiet");
    (void)gitrun_kit_append_line(target, "--end-of-options");
    (void)gitrun_kit_append_pair(target, words_kit.first.hex, "^{commit}^{tree}");
    (void)gitrun_tree_of(&words_git, &words_kit.first, &out_id);
    gitrun_kit_add_common_words(target);
    (void)gitrun_kit_append_line(target, "show-ref");
    (void)gitrun_kit_append_line(target, "--verify");
    (void)gitrun_kit_append_line(target, "--hash");
    (void)gitrun_kit_append_line(target, "refs/heads/latest");
    (void)gitrun_id_of(&words_git, core_str_from_cstr("refs/heads/latest"), &out_id);
    gitrun_kit_add_common_words(target);
    (void)gitrun_kit_append_line(target, "merge-base");
    (void)gitrun_kit_append_line(target, "--is-ancestor");
    (void)gitrun_kit_append_line(target, words_kit.first.hex);
    (void)gitrun_kit_append_line(target, words_kit.second.hex);
    (void)gitrun_is_before(&words_git, &words_kit.first, &words_kit.second, &before);
}

static void record_joins(gitrun_kit_buf *target) {
    gitrun_joined joined;
    gitrun_join_order plain = {.ours = &words_kit.first, .theirs = &words_kit.second, .ancestor = NULL};
    gitrun_join_order based = {.ours = &words_kit.first, .theirs = &words_kit.second, .ancestor = &words_kit.third};
    gitrun_kit_add_common_words(target);
    (void)gitrun_kit_append_line(target, "merge-tree");
    (void)gitrun_kit_append_line(target, "--write-tree");
    (void)gitrun_kit_append_line(target, "-z");
    (void)gitrun_kit_append_line(target, "--name-only");
    (void)gitrun_kit_append_line(target, "--no-messages");
    (void)gitrun_kit_append_line(target, words_kit.first.hex);
    (void)gitrun_kit_append_line(target, words_kit.second.hex);
    (void)gitrun_join(&words_git, &plain, &joined);
    gitrun_kit_add_common_words(target);
    (void)gitrun_kit_append_line(target, "merge-tree");
    (void)gitrun_kit_append_line(target, "--write-tree");
    (void)gitrun_kit_append_line(target, "-z");
    (void)gitrun_kit_append_line(target, "--name-only");
    (void)gitrun_kit_append_line(target, "--no-messages");
    (void)gitrun_kit_append_pair(target, "--merge-base=", words_kit.third.hex);
    (void)gitrun_kit_append_line(target, words_kit.first.hex);
    (void)gitrun_kit_append_line(target, words_kit.second.hex);
    (void)gitrun_join(&words_git, &based, &joined);
}

static void record_lay_and_commit(gitrun_kit_buf *target) {
    gitrun_id out_id;
    gitrun_commit_order commit_order = {
        .tree = &words_kit.first,
        .parent = &words_kit.second,
        .person = core_str_from_cstr("Ann Example"),
        .address = core_str_from_cstr("ann@example.invalid"),
        .seconds = 5u,
        .message = core_str_from_cstr("hello"),
    };
    gitrun_kit_add_common_words(target);
    (void)gitrun_kit_append_line(target, "read-tree");
    (void)gitrun_kit_append_line(target, words_kit.first.hex);
    gitrun_kit_add_common_words(target);
    (void)gitrun_kit_append_line(target, "checkout-index");
    (void)gitrun_kit_append_line(target, "-a");
    (void)gitrun_lay(&words_git, &words_kit.first, words_kit.work);
    gitrun_kit_add_common_words(target);
    (void)gitrun_kit_append_line(target, "commit-tree");
    (void)gitrun_kit_append_line(target, words_kit.first.hex);
    (void)gitrun_kit_append_line(target, "-p");
    (void)gitrun_kit_append_line(target, words_kit.second.hex);
    (void)gitrun_commit(&words_git, &commit_order, &out_id);
}

static void record_move(gitrun_kit_buf *target) {
    gitrun_move_order move_order = {
        .name = core_str_from_cstr("refs/heads/latest"),
        .from = &words_kit.first,
        .into = &words_kit.second,
    };
    gitrun_kit_add_common_words(target);
    (void)gitrun_kit_append_line(target, "update-ref");
    (void)gitrun_kit_append_line(target, "--no-deref");
    (void)gitrun_kit_append_line(target, "refs/heads/latest");
    (void)gitrun_kit_append_line(target, words_kit.second.hex);
    (void)gitrun_kit_append_line(target, words_kit.first.hex);
    (void)gitrun_move(&words_git, &move_order);
}

static void t_every_call_has_exactly_these_words(ctest_t *test) {
    gitrun_kit_buf target = {expected_words, sizeof expected_words, 0u};
    CHECK(test, gitrun_kit_setup(&words_kit, &words_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&words_kit,
                                  "printf '%s\\n' \"$@\" >> \"$GIT_DIR/words\"\n"
                                  "echo aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
    record_first_half(&target);
    record_joins(&target);
    record_lay_and_commit(&target);
    record_move(&target);
    CHECK(test, gitrun_kit_path_of(&words_kit, "words", path_slot, sizeof path_slot));
    size_t got = gitrun_kit_read_file(path_slot, actual_words, sizeof actual_words);
    CHECK_EQ_MEM(test, actual_words, got, expected_words, target.used);
}

static void t_nothing_of_our_environment_gets_through(ctest_t *test) {
    gitrun_id out_id;
    CHECK(test, gitrun_kit_setup(&words_kit, &words_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&words_kit,
                                  "env | sort > \"$GIT_DIR/names\"\n"
                                  "echo aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
    CHECK_EQ_I64(test, gitrun_id_of(&words_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_OK);
    CHECK(test, gitrun_kit_path_of(&words_kit, "names", path_slot, sizeof path_slot));
    size_t got = gitrun_kit_read_file(path_slot, actual_words, sizeof actual_words);
    CHECK(test, gitrun_kit_env_common_ok(actual_words, got, words_kit.home));
}

static bool has_commit_line(core_str_t text, const char *line) {
    core_str_t rest = text;
    core_str_t row = {NULL, 0u};
    core_str_t wanted = core_str_from_cstr(line);
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &row, &rest)) {
        if (core_str_eq(row, wanted)) {
            return true;
        }
    }
    return false;
}

static void t_a_commit_carries_its_person_and_time(ctest_t *test) {
    gitrun_id out_id;
    gitrun_commit_order order = {
        .tree = &words_kit.first,
        .parent = &words_kit.second,
        .person = core_str_from_cstr("Ann Example"),
        .address = core_str_from_cstr("ann@example.invalid"),
        .seconds = 5u,
        .message = core_str_from_cstr("msg"),
    };
    CHECK(test, gitrun_kit_setup(&words_kit, &words_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&words_kit,
                                  "env | sort > \"$GIT_DIR/names\"\n"
                                  "echo aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
    CHECK_EQ_I64(test, gitrun_commit(&words_git, &order, &out_id), GITRUN_OK);
    CHECK(test, gitrun_kit_path_of(&words_kit, "names", path_slot, sizeof path_slot));
    size_t got = gitrun_kit_read_file(path_slot, actual_words, sizeof actual_words);
    core_str_t all = {actual_words, got};
    CHECK(test, has_commit_line(all, "GIT_AUTHOR_NAME=Ann Example"));
    CHECK(test, has_commit_line(all, "GIT_AUTHOR_EMAIL=ann@example.invalid"));
    CHECK(test, has_commit_line(all, "GIT_AUTHOR_DATE=@5 +0000"));
    CHECK(test, has_commit_line(all, "GIT_COMMITTER_NAME=Ann Example"));
    CHECK(test, has_commit_line(all, "GIT_COMMITTER_EMAIL=ann@example.invalid"));
    CHECK(test, has_commit_line(all, "GIT_COMMITTER_DATE=@5 +0000"));
}

static void check_message_length(ctest_t *test, size_t length) {
    gitrun_id out_id;
    for (size_t index = 0u; index < length; index++) {
        message_bytes[index] = (char)('a' + (index % 26u));
    }
    gitrun_commit_order order = {
        .tree = &words_kit.first,
        .parent = &words_kit.second,
        .person = core_str_from_cstr("Ann Example"),
        .address = core_str_from_cstr("ann@example.invalid"),
        .seconds = 5u,
        .message = {message_bytes, length},
    };
    CHECK_EQ_I64(test, gitrun_commit(&words_git, &order, &out_id), GITRUN_OK);
    CHECK(test, gitrun_kit_path_of(&words_kit, "message", path_slot, sizeof path_slot));
    size_t got = gitrun_kit_read_file(path_slot, message_read, sizeof message_read);
    CHECK_EQ_MEM(test, message_read, got, message_bytes, length);
}

static void t_the_message_arrives_whole(ctest_t *test) {
    CHECK(test, gitrun_kit_setup(&words_kit, &words_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&words_kit,
                                  "cat > \"$GIT_DIR/message\"\n"
                                  "echo aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
    check_message_length(test, 1u);
    check_message_length(test, GITRUN_MESSAGE_BYTES);
}

CTEST_SUITE("gitrun_words",
    {"every_call_has_exactly_these_words", t_every_call_has_exactly_these_words},
    {"nothing_of_our_environment_gets_through", t_nothing_of_our_environment_gets_through},
    {"a_commit_carries_its_person_and_time", t_a_commit_carries_its_person_and_time},
    {"the_message_arrives_whole", t_the_message_arrives_whole})
