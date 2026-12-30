#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "lib/io/gitrun/src/gitrun_parts.h"
#include "lib/io/posix_fs/posix_fs.h"

static const uint64_t GITRUN_SECONDS_MAX = 253402300799ULL;

static bool scan_empty(void *iterator) {
    char entry[POSIX_FS_NAME_BUF];
    int64_t step;
    do {
        do {
            step = posix_fs_sys_libc.dir_next(NULL, iterator, entry);
        } while (step == -EINTR);
        if (step > 0 && strcmp(entry, ".") != 0 && strcmp(entry, "..") != 0) {
            return false;
        }
    } while (step > 0);
    return step == 0;
}

static bool folder_is_empty(const char *folder) {
    int64_t opened = posix_fs_sys_libc.open_dir(NULL, folder);
    int32_t descriptor = -1;
    void *iterator = NULL;
    if (opened < 0 || !pproc_int32_of(opened, &descriptor)) {
        if (opened >= 0) {
            (void)pproc_sys_libc.close(NULL, opened);
        }
        return false;
    }
    bool empty = posix_fs_sys_libc.dir_begin(NULL, descriptor, &iterator) >= 0;
    if (empty) {
        empty = scan_empty(iterator);
        posix_fs_sys_libc.dir_end(NULL, iterator);
    }
    (void)posix_fs_sys_libc.close(NULL, descriptor);
    return empty;
}

static const char *build_index_path(gitrun *git, const char *folder) {
    static const char suffix[] = ".index";
    size_t length = strlen(folder);
    size_t need = length + sizeof suffix;
    if (need > GITRUN_TEXT_BYTES) {
        return NULL;
    }
    memcpy(git->text, folder, length);
    memcpy(git->text + length, suffix, sizeof suffix);
    return git->text;
}

static bool index_is_missing(gitrun *git, const char *folder) {
    posix_fs_lstat_info info;
    const char *path = build_index_path(git, folder);
    return path != NULL && posix_fs_lstat(path, &info) == POSIX_FS_LSTAT_MISSING;
}

static void remove_index(gitrun *git, const char *folder) {
    const char *path = build_index_path(git, folder);
    if (path != NULL) {
        (void)remove(path);
    }
}

static void add_lay_environment(gitrun *git, const char *folder) {
    core_str_t index_parts[3] = {
        core_str_from_cstr("GIT_INDEX_FILE="),
        core_str_from_cstr(folder),
        core_str_from_cstr(".index"),
    };
    gitrun_word_all(git, &git->environment, index_parts, sizeof index_parts / sizeof index_parts[0]);
    gitrun_word(git, &git->environment, "GIT_WORK_TREE=", folder);
}

static gitrun_result lay_read_tree(gitrun *git, const gitrun_id *tree, const char *folder) {
    gitrun_begin(git);
    add_lay_environment(git, folder);
    gitrun_word(git, &git->arguments, "read-tree", "");
    gitrun_word(git, &git->arguments, tree->hex, "");
    return gitrun_run(git);
}

static gitrun_result lay_checkout(gitrun *git, const char *folder) {
    gitrun_begin(git);
    add_lay_environment(git, folder);
    gitrun_word(git, &git->arguments, "checkout-index", "");
    gitrun_word(git, &git->arguments, "-a", "");
    return gitrun_run(git);
}

gitrun_result gitrun_lay(gitrun *git, const gitrun_id *tree, const char *folder) {
    if (git == NULL || !gitrun_id_ok(tree, false) || !gitrun_path_ok(folder)) {
        return gitrun_refuse(git);
    }
    if (!folder_is_empty(folder) || !index_is_missing(git, folder)) {
        return gitrun_refuse(git);
    }
    gitrun_result result = lay_read_tree(git, tree, folder);
    if (result == GITRUN_OK) {
        result = lay_checkout(git, folder);
    }
    remove_index(git, folder);
    return result;
}

static bool commit_order_ok(const gitrun_commit_order *order) {
    if (order == NULL || !gitrun_id_ok(order->tree, false) || !gitrun_id_ok(order->parent, false)) {
        return false;
    }
    if (!gitrun_person_ok(order->person) || !gitrun_person_ok(order->address)) {
        return false;
    }
    return order->seconds <= GITRUN_SECONDS_MAX && gitrun_message_ok(order->message);
}

static void add_commit_environment(gitrun *git, const gitrun_commit_order *order) {
    gitrun_word_span(git, &git->environment, core_str_from_cstr("GIT_AUTHOR_NAME="), order->person);
    gitrun_word_span(git, &git->environment, core_str_from_cstr("GIT_AUTHOR_EMAIL="), order->address);
    gitrun_env_date(git, "GIT_AUTHOR_DATE=@", order->seconds);
    gitrun_word_span(git, &git->environment, core_str_from_cstr("GIT_COMMITTER_NAME="), order->person);
    gitrun_word_span(git, &git->environment, core_str_from_cstr("GIT_COMMITTER_EMAIL="), order->address);
    gitrun_env_date(git, "GIT_COMMITTER_DATE=@", order->seconds);
}

gitrun_result gitrun_commit(gitrun *git, const gitrun_commit_order *order, gitrun_id *commit) {
    if (commit != NULL) {
        memset(commit, 0, sizeof *commit);
    }
    if (git == NULL || commit == NULL || !commit_order_ok(order)) {
        return gitrun_refuse(git);
    }
    gitrun_begin(git);
    add_commit_environment(git, order);
    gitrun_word(git, &git->arguments, "commit-tree", "");
    gitrun_word(git, &git->arguments, order->tree->hex, "");
    gitrun_word(git, &git->arguments, "-p", "");
    gitrun_word(git, &git->arguments, order->parent->hex, "");
    git->input = order->message;
    gitrun_result result = gitrun_run(git);
    if (result != GITRUN_OK) {
        return result;
    }
    return gitrun_answer_id(git, commit) ? GITRUN_OK : GITRUN_STRANGE_ANSWER;
}

gitrun_result gitrun_move(gitrun *git, const gitrun_move_order *order) {
    if (git == NULL || order == NULL || !gitrun_name_ok(order->name)) {
        return gitrun_refuse(git);
    }
    if (!gitrun_id_ok(order->from, true) || !gitrun_id_ok(order->into, false)) {
        return gitrun_refuse(git);
    }
    gitrun_begin(git);
    gitrun_word(git, &git->arguments, "update-ref", "");
    gitrun_word(git, &git->arguments, "--no-deref", "");
    gitrun_word_span(git, &git->arguments, order->name, (core_str_t){NULL, 0u});
    gitrun_word(git, &git->arguments, order->into->hex, "");
    gitrun_word(git, &git->arguments, order->from->hex, "");
    return gitrun_run(git);
}
