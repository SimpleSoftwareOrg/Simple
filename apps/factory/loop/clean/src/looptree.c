#include "apps/factory/loop/clean/looptree.h"

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "apps/factory/loop/clean/src/looptree_open.h"
#include "apps/factory/loop/read/looptext.h"

extern int64_t syscall(int64_t number, ...);
extern int32_t fstatat(int32_t above, const char *name, struct stat *facts, int32_t flags);
extern int32_t renameat(int32_t above, const char *name, int32_t into, const char *other);
extern int32_t unlinkat(int32_t above, const char *name, int32_t flags);

enum {
    LOOPTREE_THE_LINK_ITSELF = 0x100,
    LOOPTREE_REMOVE_FOLDER = 0x200,
    LOOPTREE_LENGTH_AT = 16,
    LOOPTREE_NAME_AT = 19,
    LOOPTREE_BYTE = 256,
    LOOPTREE_BLOCK = 512,
    LOOPTREE_LIFT_BYTES = 32
};

static const char looptree_name[] = "buck-out";

static loopworld_tree looptree_trouble(int32_t error) {
    if (error == ENOENT) return LOOPWORLD_NOTHING;
    return error == ELOOP || error == ENOTDIR || error == EXDEV ? LOOPWORLD_REFUSED : LOOPWORLD_BROKEN;
}

static loopworld_tree looptree_find(looptree *tree, const loopworld_output *output, int32_t *run) {
    int32_t runs;
    int32_t error;
    *run = -1;
    tree->output = output;
    if (output->run <= 0 || !looptext_copy(tree->runs, sizeof tree->runs, output->runs)) return LOOPWORLD_BROKEN;
    (void)snprintf(tree->run, sizeof tree->run, "%llu", (unsigned long long)output->run);
    runs = looptree_open_top(tree->runs);
    if (runs < 0) return errno == ENOENT ? LOOPWORLD_NOTHING : LOOPWORLD_BROKEN;
    *run = looptree_open_below(runs, tree->run);
    error = errno;
    (void)close(runs);
    return *run < 0 ? looptree_trouble(error) : LOOPWORLD_PLAIN;
}

loopworld_tree looptree_look(looptree *tree, const loopworld_output *output) {
    int32_t run;
    int32_t folder;
    int32_t error;
    const loopworld_tree found = looptree_find(tree, output, &run);
    if (found != LOOPWORLD_PLAIN) return found;
    folder = looptree_open_below(run, looptree_name);
    error = errno;
    (void)close(run);
    if (folder < 0) return looptree_trouble(error);
    (void)close(folder);
    return LOOPWORLD_PLAIN;
}

static bool looptree_lift(looptree *tree, int32_t above, const char *name) {
    char other[LOOPTREE_LIFT_BYTES];
    const int32_t folder = looptree_open_whole(above, name);
    bool taken = folder >= 0;
    if (taken) (void)close(folder);
    while (taken) {
        tree->lifted++;
        (void)snprintf(other, sizeof other, "lifted-%llu", (unsigned long long)tree->lifted);
        if (renameat(above, name, tree->level[0].folder, other) == 0) {
            tree->again = true;
            return true;
        }
        taken = errno == ENOTEMPTY || errno == EEXIST || errno == ENOTDIR;
    }
    return false;
}

static bool looptree_enter(looptree *tree, int32_t above, const char *name) {
    looptree_level *level = &tree->level[tree->deep];
    if (tree->deep == LOOPTREE_DEEP) return looptree_lift(tree, above, name);
    level->folder = looptree_open_whole(above, name);
    level->above = above;
    level->name = name;
    level->place = 0;
    level->length = 0;
    if (level->folder < 0) return false;
    tree->deep++;
    return true;
}

static bool looptree_once_more(looptree *tree, looptree_level *level) {
    if (tree->deep != 1 || !tree->again || (errno != ENOTEMPTY && errno != EEXIST)) return false;
    tree->again = false;
    level->place = 0;
    level->length = 0;
    return lseek(level->folder, 0, SEEK_SET) == 0;
}

static bool looptree_leave(looptree *tree) {
    looptree_level *level = &tree->level[tree->deep - 1u];
    if (unlinkat(level->above, level->name, LOOPTREE_REMOVE_FOLDER) != 0) return looptree_once_more(tree, level);
    tree->deep--;
    (void)close(level->folder);
    return true;
}

static bool looptree_fill(looptree_level *level) {
    const int64_t length = syscall(SYS_getdents64, level->folder, level->text, sizeof level->text);
    level->place = 0;
    level->length = length > 0 && length <= LOOPTREE_BATCH ? length & UINT32_MAX : 0u;
    return length >= 0;
}

static bool looptree_next(looptree_level *level, const char **name) {
    const unsigned char *entry = level->text + level->place;
    uint32_t length;
    *name = NULL;
    if (level->place == level->length) {
        if (!looptree_fill(level)) return false;
        if (level->length == 0) return true;
        entry = level->text;
    }
    if (level->length - level->place <= LOOPTREE_NAME_AT) return false;
    length = entry[LOOPTREE_LENGTH_AT] + LOOPTREE_BYTE * (uint32_t)entry[LOOPTREE_LENGTH_AT + 1];
    if (length <= LOOPTREE_NAME_AT || length > level->length - level->place) return false;
    level->place += length;
    *name = (const char *)entry + LOOPTREE_NAME_AT;
    return memchr(*name, '\0', length - LOOPTREE_NAME_AT) != NULL;
}

static bool looptree_remove(looptree *tree, const looptree_level *level, const char *name) {
    struct stat facts;
    if (fstatat(level->folder, name, &facts, LOOPTREE_THE_LINK_ITSELF) != 0) return errno == ENOENT;
    if (S_ISDIR(facts.st_mode)) return looptree_enter(tree, level->folder, name);
    if (unlinkat(level->folder, name, 0) != 0) return errno == ENOENT;
    if (S_ISREG(facts.st_mode) && facts.st_nlink == 1u && facts.st_blocks > 0) tree->bytes += (uint64_t)facts.st_blocks * LOOPTREE_BLOCK;
    return true;
}

static bool looptree_step(looptree *tree) {
    looptree_level *level = &tree->level[tree->deep - 1u];
    const char *name;
    if (!looptree_next(level, &name)) return false;
    if (name == NULL) return looptree_leave(tree);
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) return true;
    return looptree_remove(tree, level, name);
}

static void looptree_close(looptree *tree) {
    while (tree->deep > 0) {
        tree->deep--;
        (void)close(tree->level[tree->deep].folder);
    }
}

loopworld_tree looptree_clear(looptree *tree, const loopworld_output *output, uint64_t *bytes) {
    int32_t run;
    bool good;
    const loopworld_tree found = looptree_find(tree, output, &run);
    tree->bytes = 0;
    tree->deep = 0;
    tree->lifted = 0;
    tree->again = false;
    *bytes = 0;
    if (found != LOOPWORLD_PLAIN) return found;
    good = looptree_enter(tree, run, looptree_name);
    while (good && tree->deep > 0) {
        output->beat(output->context);
        good = looptree_step(tree);
    }
    looptree_close(tree);
    (void)close(run);
    *bytes = tree->bytes;
    return good ? LOOPWORLD_TAKEN : LOOPWORLD_BROKEN;
}
