#include <string.h>

#include "lib/io/gitrun/src/gitrun_parts.h"

gitrun_result gitrun_tree_of(gitrun *git, const gitrun_id *commit, gitrun_id *tree) {
    if (tree != NULL) {
        memset(tree, 0, sizeof *tree);
    }
    if (git == NULL || tree == NULL || !gitrun_id_ok(commit, false)) {
        return gitrun_refuse(git);
    }
    gitrun_begin(git);
    gitrun_word(git, &git->arguments, "rev-parse", "");
    gitrun_word(git, &git->arguments, "--verify", "");
    gitrun_word(git, &git->arguments, "--quiet", "");
    gitrun_word(git, &git->arguments, "--end-of-options", "");
    gitrun_word(git, &git->arguments, commit->hex, "^{commit}^{tree}");
    gitrun_result result = gitrun_run(git);
    if (result != GITRUN_OK) {
        return result;
    }
    return gitrun_answer_id(git, tree) ? GITRUN_OK : GITRUN_STRANGE_ANSWER;
}

gitrun_result gitrun_id_of(gitrun *git, core_str_t name, gitrun_id *out_id) {
    if (out_id != NULL) {
        memset(out_id, 0, sizeof *out_id);
    }
    if (git == NULL || out_id == NULL || !gitrun_name_ok(name)) {
        return gitrun_refuse(git);
    }
    gitrun_begin(git);
    gitrun_word(git, &git->arguments, "show-ref", "");
    gitrun_word(git, &git->arguments, "--verify", "");
    gitrun_word(git, &git->arguments, "--hash", "");
    gitrun_word_span(git, &git->arguments, name, (core_str_t){NULL, 0u});
    gitrun_result result = gitrun_run(git);
    if (result != GITRUN_OK) {
        return result;
    }
    return gitrun_answer_id(git, out_id) ? GITRUN_OK : GITRUN_STRANGE_ANSWER;
}

static void add_before_words(gitrun *git, const gitrun_id *older, const gitrun_id *newer) {
    gitrun_begin(git);
    gitrun_word(git, &git->arguments, "merge-base", "");
    gitrun_word(git, &git->arguments, "--is-ancestor", "");
    gitrun_word(git, &git->arguments, older->hex, "");
    gitrun_word(git, &git->arguments, newer->hex, "");
}

static bool pair_ok(const gitrun_id *older, const gitrun_id *newer) {
    return gitrun_id_ok(older, false) && gitrun_id_ok(newer, false);
}

static bool said_nothing(const gitrun *git) {
    return git->output_used == 0u && git->said_used == 0u;
}

gitrun_result gitrun_is_before(gitrun *git, const gitrun_id *older, const gitrun_id *newer, bool *before) {
    if (before != NULL) {
        *before = false;
    }
    if (git == NULL || before == NULL || !pair_ok(older, newer)) {
        return gitrun_refuse(git);
    }
    add_before_words(git, older, newer);
    gitrun_result result = gitrun_run(git);
    bool silent = said_nothing(git);
    if (result == GITRUN_OK) {
        *before = silent;
        return silent ? GITRUN_OK : GITRUN_STRANGE_ANSWER;
    }
    return silent && result == GITRUN_SAID_NO && git->code == 1 ? GITRUN_OK : result;
}

static bool paths_valid(core_str_t rest) {
    if (rest.len == 0u) {
        return true;
    }
    if (rest.ptr[rest.len - 1u] != '\0') {
        return false;
    }
    size_t start = 0u;
    for (size_t index = 0u; index < rest.len; index++) {
        if (rest.ptr[index] == '\0') {
            if (index == start) {
                return false;
            }
            start = index + 1u;
        }
    }
    return true;
}

bool gitrun_read_joined(core_str_t answer, bool conflict, gitrun_joined *joined) {
    if (joined == NULL) {
        return false;
    }
    memset(joined, 0, sizeof *joined);
    if (answer.ptr == NULL || answer.len < GITRUN_ID_BYTES + 1u || answer.ptr[GITRUN_ID_BYTES] != '\0') {
        return false;
    }
    core_str_t rest = {answer.ptr + GITRUN_ID_BYTES + 1u, answer.len - GITRUN_ID_BYTES - 1u};
    bool ok = conflict ? paths_valid(rest) : rest.len == 0u;
    if (!ok || !gitrun_id_from((core_str_t){answer.ptr, GITRUN_ID_BYTES}, &joined->tree)) {
        memset(joined, 0, sizeof *joined);
        return false;
    }
    joined->paths = rest;
    return true;
}

bool gitrun_next_path(core_str_t *paths, core_str_t *path) {
    if (path != NULL) {
        *path = (core_str_t){NULL, 0u};
    }
    if (paths == NULL || path == NULL || paths->ptr == NULL || paths->len == 0u) {
        return false;
    }
    const char *found = memchr(paths->ptr, '\0', paths->len);
    if (found == NULL) {
        return false;
    }
    size_t length = (size_t)(found - paths->ptr);
    *path = (core_str_t){paths->ptr, length};
    paths->ptr += length + 1u;
    paths->len -= length + 1u;
    return true;
}

static bool join_order_ok(const gitrun_join_order *order) {
    if (order == NULL || !gitrun_id_ok(order->ours, false) || !gitrun_id_ok(order->theirs, false)) {
        return false;
    }
    return order->ancestor == NULL || gitrun_id_ok(order->ancestor, false);
}

static void add_join_words(gitrun *git, const gitrun_join_order *order) {
    gitrun_begin(git);
    gitrun_word(git, &git->arguments, "merge-tree", "");
    gitrun_word(git, &git->arguments, "--write-tree", "");
    gitrun_word(git, &git->arguments, "-z", "");
    gitrun_word(git, &git->arguments, "--name-only", "");
    gitrun_word(git, &git->arguments, "--no-messages", "");
    if (order->ancestor != NULL) {
        gitrun_word(git, &git->arguments, "--merge-base=", order->ancestor->hex);
    }
    gitrun_word(git, &git->arguments, order->ours->hex, "");
    gitrun_word(git, &git->arguments, order->theirs->hex, "");
}

static gitrun_result judge_joined(gitrun *git, gitrun_result result, gitrun_joined *joined) {
    core_str_t answer = {git->setup.output, git->output_used};
    if (result == GITRUN_OK) {
        return gitrun_read_joined(answer, false, joined) ? GITRUN_OK : GITRUN_STRANGE_ANSWER;
    }
    if (result == GITRUN_SAID_NO && git->code == 1 && git->output_used > 0u) {
        return gitrun_read_joined(answer, true, joined) ? GITRUN_CONFLICT : GITRUN_STRANGE_ANSWER;
    }
    return result;
}

gitrun_result gitrun_join(gitrun *git, const gitrun_join_order *order, gitrun_joined *joined) {
    if (joined != NULL) {
        memset(joined, 0, sizeof *joined);
    }
    if (git == NULL || joined == NULL || !join_order_ok(order)) {
        return gitrun_refuse(git);
    }
    add_join_words(git, order);
    return judge_joined(git, gitrun_run(git), joined);
}
