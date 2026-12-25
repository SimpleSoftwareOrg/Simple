#include "lib/drv/treeput/tests/treeput_real.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/treeput/tests/treeput_calls.h"

enum { OWN_MODE = 0700, FILE_MODE = 0600, ALL_MODES = 0777, PROGRAM_MODE = 0755, PLAIN_MODE = 0644, ROOT_BYTES = 512, ENTRY_BYTES = 300 };

enum { OUTSIDE_FILES = 3, OUTSIDE_NAME_BYTES = 9 };

typedef struct walked {
    const treeputkit_tree *tree;
    uint32_t folders[TREEPUTKIT_PATHS + 1];
    uint32_t waiting;
    uint32_t entries;
    int32_t top;
} walked;

static const char mine[] = "mine";
static const char *const outside_names[] = {"a", "a-", "b.c"};
static char root_path[ROOT_BYTES];

static bool put_file(int above, const char *name, core_str_t text) {
    const int file = openat(above, name, CALL_OPEN_WRITE, FILE_MODE);
    const bool good = file >= 0 && write(file, text.ptr, text.len) == (ssize_t)text.len;
    return file >= 0 && close(file) == 0 && good;
}

static bool file_is(int above, const char *name, core_str_t text) {
    static char bytes[TREEPUTKIT_TEXT_ROOM + 1];
    const int file = openat(above, name, CALL_OPEN_FILE);
    const ssize_t length = file < 0 ? -1 : read(file, bytes, sizeof bytes);
    if (file >= 0) (void)close(file);
    return length == (ssize_t)text.len && memcmp(bytes, text.ptr, text.len) == 0;
}

static core_str_t commit_of(const treerows_row *row) {
    return (core_str_t){(const char *)row->content, 1};
}

static bool lay_repository(void *context, const treeput_place *place, const treerows_entry *entry) {
    bool good;
    int folder;
    (void)context;
    if (treeputstop_stopped()) return false;
    if (mkdirat(place->above, place->name, OWN_MODE) != 0 && errno != EEXIST) return false;
    folder = openat(place->above, place->name, CALL_OPEN_FOLDER);
    good = folder >= 0 && put_file(folder, "commit", commit_of(entry->row));
    return folder >= 0 && close(folder) == 0 && good;
}

static int make_folder(int above, const char *name) {
    return mkdirat(above, name, OWN_MODE) == 0 ? openat(above, name, CALL_OPEN_FOLDER) : -1;
}

static bool name_root(void) {
    const char *base = getenv("TMPDIR");
    const char *under = base == NULL || base[0] == '\0' ? "." : base;
    const int32_t length = snprintf(root_path, sizeof root_path, "%s/treeput-%ld", under, (long)getpid());
    return length > 0 && length < ROOT_BYTES;
}

static bool make_outside(int root) {
    const int outside = make_folder(root, "outside");
    bool good = outside >= 0;
    for (size_t place = 0; place < OUTSIDE_FILES && good; place++) good = put_file(outside, outside_names[place], core_str_from_cstr(mine));
    return outside >= 0 && close(outside) == 0 && good;
}

bool treeputreal_begin(treeputreal *real) {
    treeputstop_after(TREEPUTREAL_NEVER);
    memset(real, 0, sizeof *real);
    if (!name_root()) return false;
    real->root = make_folder(CALL_HERE, root_path);
    if (real->root < 0) return false;
    real->slot = make_folder(real->root, "slot");
    return real->slot >= 0 && make_outside(real->root);
}

bool treeputreal_outside_is_untouched(const treeputreal *real) {
    static char names[ROOT_BYTES];
    const treeput_place place = {real->root, "outside"};
    const int outside = treeput_sys_libc.open(NULL, &place);
    bool good = outside >= 0 && treeput_sys_libc.list(NULL, outside, names, sizeof names) == OUTSIDE_NAME_BYTES;
    for (size_t number = 0; number < OUTSIDE_FILES && good; number++) good = file_is(outside, outside_names[number], core_str_from_cstr(mine));
    if (outside >= 0) (void)close(outside);
    return good;
}

treeput_rc treeputreal_to(treeputreal *real, const treeputkit_version *held, const treeputkit_version *wanted) {
    const treeput_config config = {.sys = &treeputstop_sys,
                                   .source = {NULL, treeputkit_bytes, lay_repository},
                                   .machine_start = real->machine_start,
                                   .folder = real->slot};
    memset(&real->folder, 1, sizeof real->folder);
    if (!treeput_init(&real->folder, &config)) return TREEPUT_ARGUMENT;
    return treeput_to(&real->folder, held == NULL ? NULL : &held->view, &wanted->view);
}

static bool remove_outside(int root) {
    const treeput_place place = {root, "outside"};
    const int outside = treeput_sys_libc.open(NULL, &place);
    if (outside < 0) return false;
    for (size_t number = 0; number < OUTSIDE_FILES; number++) (void)unlinkat(outside, outside_names[number], 0);
    return close(outside) == 0 && unlinkat(root, "outside", CALL_REMOVE_FOLDER) == 0;
}

bool treeputreal_end(treeputreal *real) {
    static const treeputkit_version nothing;
    bool good;
    treeputstop_after(TREEPUTREAL_NEVER);
    good = treeputreal_to(real, NULL, &nothing) == TREEPUT_OK && treeputreal_outside_is_untouched(real);
    good = unlinkat(real->slot, "tree", CALL_REMOVE_FOLDER) == 0 && unlinkat(real->slot, "note", 0) == 0 && good;
    good = close(real->slot) == 0 && unlinkat(real->root, "slot", CALL_REMOVE_FOLDER) == 0 && good;
    good = remove_outside(real->root) && good;
    return close(real->root) == 0 && rmdir(root_path) == 0 && good;
}

static bool link_is(int above, const char *name, core_str_t target) {
    static char bytes[ENTRY_BYTES];
    const ssize_t length = readlinkat(above, name, bytes, sizeof bytes);
    return length == (ssize_t)target.len && memcmp(bytes, target.ptr, target.len) == 0;
}

static bool commit_is(int above, const char *name, core_str_t commit) {
    static char path[ENTRY_BYTES];
    const int32_t length = snprintf(path, sizeof path, "%s/commit", name);
    return length > 0 && length < ENTRY_BYTES && file_is(above, path, commit);
}

static bool row_is(const walked *walk, const char *path, const treerows_row *row, mode_t mode) {
    const mode_t rights = row->mode == TREEROWS_EXECUTABLE ? PROGRAM_MODE : PLAIN_MODE;
    core_str_t bytes;
    if (row->mode == TREEROWS_REPOSITORY) return S_ISDIR(mode) && commit_is(walk->top, path, commit_of(row));
    if (!treeputkit_bytes(NULL, row, &bytes)) return false;
    if (row->mode == TREEROWS_LINK) return __S_ISTYPE(mode, __S_IFLNK) && link_is(walk->top, path, bytes);
    return S_ISREG(mode) && (mode & ALL_MODES) == rights && file_is(walk->top, path, bytes);
}

static bool entry_is(walked *walk, const char *path) {
    const uint32_t number = treeputkit_number(core_str_from_cstr(path));
    struct stat facts;
    walk->entries++;
    if (number == TREEPUTKIT_PATHS || fstatat(walk->top, path, &facts, CALL_THE_LINK_ITSELF) != 0) return false;
    if (walk->tree->rows[number].mode != TREEROWS_GONE) return row_is(walk, path, &walk->tree->rows[number], facts.st_mode);
    if (!S_ISDIR(facts.st_mode) || !treeputkit_is_folder(walk->tree, number)) return false;
    walk->folders[walk->waiting] = number;
    walk->waiting++;
    return true;
}

static bool is_inner(const struct dirent *entry) {
    return strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0;
}

static bool folder_is(walked *walk, uint32_t folder) {
    static char below[ENTRY_BYTES];
    const bool is_top = folder == TREEPUTKIT_PATHS;
    const char *path = is_top ? "." : treeputkit_path(folder).ptr;
    const int opened = openat(walk->top, path, CALL_OPEN_FOLDER);
    DIR *listing = opened < 0 ? NULL : fdopendir(opened);
    bool good = listing != NULL;
    if (listing == NULL) return false;
    for (const struct dirent *entry = readdir(listing); entry != NULL && good; entry = readdir(listing)) {
        if (!is_inner(entry)) continue;
        (void)snprintf(below, sizeof below, "%s%s%s", is_top ? "" : path, is_top ? "" : "/", entry->d_name);
        good = entry_is(walk, below);
    }
    return closedir(listing) == 0 && good;
}

static bool only_note_and_tree(const treeputreal *real) {
    static char names[ROOT_BYTES];
    struct stat facts;
    return treeput_sys_libc.list(NULL, real->slot, names, sizeof names) == sizeof "note" + sizeof "tree"
        && fstatat(real->slot, "note", &facts, CALL_THE_LINK_ITSELF) == 0 && S_ISREG(facts.st_mode);
}

bool treeputreal_tree_is(const treeputreal *real, const treeputkit_tree *tree) {
    const treeput_place place = {real->slot, "tree"};
    static walked walk;
    bool good;
    walk = (walked){.tree = tree, .waiting = 1, .top = treeput_sys_libc.open(NULL, &place)};
    good = walk.top >= 0;
    walk.folders[0] = TREEPUTKIT_PATHS;
    while (good && walk.waiting != 0) {
        walk.waiting--;
        good = folder_is(&walk, walk.folders[walk.waiting]);
    }
    if (walk.top >= 0) (void)close(walk.top);
    return good && walk.entries == treeputkit_entries(tree);
}

bool treeputreal_is(const treeputreal *real, const treeputkit_tree *tree) {
    return treeputreal_tree_is(real, tree) && only_note_and_tree(real);
}
