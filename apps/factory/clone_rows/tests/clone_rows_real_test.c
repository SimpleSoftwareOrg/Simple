#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/factory/clone_rows/clone_rows.h"
#include "ctest/ctest.h"

enum { REAL_PATH = 512, REAL_WORDS = CLONE_ROWS_PIECES_MAX + 1, REAL_NAMES_FIRST = 5, REAL_NAME = 64, REAL_EXIT_NO_START = 127 };

typedef struct real_place {
    const char *before;
    const char *after;
    bool hidden;
    uint8_t reserved[7];
} real_place;

extern char *mkdtemp(char *template_name);
extern int symlink(const char *target, const char *path);
extern int lstat(const char *path, struct stat *status);

static const char real_git[] = "/usr/bin/git";
static const real_place real_places[] = {
    {.before = "", .after = "", .hidden = true},
    {.before = "folder/", .after = "/top.md", .hidden = true},
    {.before = "folder/", .after = "/skills/deep.md", .hidden = true},
    {.before = "one/two/folder/", .after = "/skills/deep.md", .hidden = true},
    {.before = "file/", .after = "", .hidden = true},
    {.before = "one/two/file/", .after = "", .hidden = true},
    {.before = "near/", .after = "-notes/kept.md", .hidden = false},
    {.before = "near/my", .after = "", .hidden = false},
    {.before = "near/", .after = ".txt", .hidden = false},
};
static const real_place real_link = {.before = "link/", .after = "", .hidden = true};
static const real_place real_plain = {.before = "", .after = "", .hidden = false};
static const char *const real_kept[] = {"plain.txt", ".hidden", ".github/work.yml", "file/plain.txt", "folder/plain.txt"};
static const char *const real_begin_words[] = {real_git, "init", "--quiet", "--template=", NULL};
static const char *const real_add_words[] = {real_git, "add", "--all", NULL};
static const char *const real_commit_words[] = {real_git, "-c", "user.name=agent", "-c", "user.email=agent@local",
                                                "commit", "--quiet", "--message=base", NULL};
static const char *const real_same_words[] = {real_git, "diff", "--quiet", "HEAD", NULL};
static const char *const real_rules_words[] = {real_git, "cat-file", "-e", "HEAD:AGENTS.md", NULL};

static char real_root[] = "/tmp/clone-rows-real-XXXXXX";
static char real_mirror[REAL_PATH], real_clone[REAL_PATH], real_hooks[REAL_PATH], real_path[REAL_PATH];
static char real_names[CLONE_ROWS_PIECES_MAX][REAL_NAME];
static uint32_t real_name_count;
static clone_rows_list real_list;

static bool join(char *into, const char *folder, const real_place *place, const char *name) {
    int wrote = snprintf(into, REAL_PATH, "%s/%s%s%s", folder, place->before, name, place->after);
    return wrote > 0 && wrote < REAL_PATH;
}

static void child(const char *folder, const char *const *words) {
    char *arguments[REAL_WORDS] = {NULL};
    char *settings[CLONE_ROWS_ENV_COUNT + 1] = {NULL};
    for (size_t index = 0; index + 1u < REAL_WORDS && words[index] != NULL; index++) {
        memcpy(&arguments[index], &words[index], sizeof arguments[index]);
    }
    memcpy(settings, clone_rows_environment, sizeof clone_rows_environment);
    if (chdir(folder) == 0) (void)execve(arguments[0], arguments, settings);
    _exit(REAL_EXIT_NO_START);
}

static bool ran(const char *folder, const char *const *words) {
    int status = 0;
    pid_t started = fork();
    if (started == 0) child(folder, words);
    return started > 0 && waitpid(started, &status, 0) == started && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool ran_row(const clone_rows_spec *spec, uint8_t step) {
    const char *words[REAL_WORDS] = {NULL};
    if (!clone_rows_build(spec, step, &real_list)) return false;
    for (uint32_t index = 0; index < real_list.count; index++) {
        bool revision = real_list.pieces[index].slot == CLONE_ROWS_REVISION;
        words[index] = revision ? "HEAD" : real_list.pieces[index].text;
    }
    return ran(real_clone, words);
}

static bool make_folders(char *path) {
    for (char *spot = path + sizeof real_root; *spot != '\0'; spot++) {
        if (*spot != '/') continue;
        *spot = '\0';
        struct stat status;
        bool there = stat(path, &status) == 0 || mkdir(path, (mode_t)0700) == 0;
        *spot = '/';
        if (!there) return false;
    }
    return true;
}

static bool put_file(const real_place *place, const char *name) {
    if (!join(real_path, real_mirror, place, name) || !make_folders(real_path)) return false;
    FILE *file = fopen(real_path, "wb");
    if (file == NULL) return false;
    bool written = fputs("text\n", file) >= 0;
    return fclose(file) == 0 && written;
}

static bool put_name(const char *name) {
    for (size_t index = 0; index < sizeof real_places / sizeof real_places[0]; index++) {
        if (!put_file(&real_places[index], name)) return false;
    }
    if (!join(real_path, real_mirror, &real_link, name) || !make_folders(real_path)) return false;
    return symlink("../near", real_path) == 0;
}

static bool in_clone(const real_place *place, const char *name) {
    struct stat status;
    return join(real_path, real_clone, place, name) && lstat(real_path, &status) == 0;
}

static bool take_name(const char *text, char *name) {
    size_t len = strlen(text);
    if (len < 2u || len > REAL_NAME || text[0] != '!') return false;
    memcpy(name, text + 1, len);
    if (name[len - 2u] == '/') name[len - 2u] = '\0';
    return true;
}

static bool take_names(const clone_rows_spec *spec) {
    if (!clone_rows_build(spec, CLONE_ROWS_SPARSE, &real_list) || real_list.count <= REAL_NAMES_FIRST) return false;
    real_name_count = real_list.count - REAL_NAMES_FIRST;
    for (uint32_t index = 0; index < real_name_count; index++) {
        if (!take_name(real_list.pieces[REAL_NAMES_FIRST + index].text, real_names[index])) return false;
    }
    return true;
}

static bool make_places(void) {
    static char *const made[] = {real_mirror, real_clone, real_hooks};
    static const char *const names[] = {"mirror", "clone", "hooks"};
    if (mkdtemp(real_root) == NULL) return false;
    for (size_t index = 0; index < sizeof made / sizeof made[0]; index++) {
        if (!join(made[index], real_root, &real_plain, names[index]) || mkdir(made[index], (mode_t)0700) != 0) return false;
    }
    return true;
}

static bool make_repository(void) {
    for (uint32_t index = 0; index < real_name_count; index++) {
        if (!put_name(real_names[index])) return false;
    }
    for (size_t index = 0; index < sizeof real_kept / sizeof real_kept[0]; index++) {
        if (!put_file(&real_plain, real_kept[index])) return false;
    }
    return ran(real_mirror, real_begin_words) && ran(real_mirror, real_add_words) && ran(real_mirror, real_commit_words);
}

static void check_place(ctest_t *test, const real_place *place, const char *name) {
    bool right = in_clone(place, name) != place->hidden;
    if (!right) printf("wrong in the clone: %s\n", real_path);
    CHECK(test, right);
}

static void check_clone(ctest_t *test) {
    for (uint32_t name = 0; name < real_name_count; name++) {
        for (size_t index = 0; index < sizeof real_places / sizeof real_places[0]; index++) {
            check_place(test, &real_places[index], real_names[name]);
        }
        check_place(test, &real_link, real_names[name]);
    }
    for (size_t index = 0; index < sizeof real_kept / sizeof real_kept[0]; index++) {
        check_place(test, &real_plain, real_kept[index]);
    }
}

static void t_no_agent_file_or_folder_is_in_the_clone(ctest_t *test) {
    static const char *const remove_words[] = {"/usr/bin/rm", "-rf", "--", real_root, NULL};
    static const clone_rows_spec spec = {.git = real_git, .usage = "/usr/bin/du", .mirror = real_mirror,
                                         .hooks = real_hooks, .gate = real_mirror};
    CHECK(test, make_places());
    CHECK(test, take_names(&spec));
    CHECK_EQ_U64(test, real_name_count, 7u);
    CHECK(test, make_repository());
    CHECK(test, ran_row(&spec, CLONE_ROWS_COPY));
    CHECK(test, ran_row(&spec, CLONE_ROWS_SPARSE));
    CHECK(test, ran_row(&spec, CLONE_ROWS_SWITCH));
    check_clone(test);
    CHECK(test, ran(real_clone, real_same_words));
    CHECK(test, ran(real_clone, real_rules_words));
    CHECK(test, ran("/", remove_words));
}

CTEST_SUITE("clone_rows_real", {"no_agent_file_or_folder_is_in_the_clone", t_no_agent_file_or_folder_is_in_the_clone})
