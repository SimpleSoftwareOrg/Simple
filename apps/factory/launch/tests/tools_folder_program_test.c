#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/factory/launch/tools_folder.h"
#include "apps/factory/launch/tools_folder_test.h"
#include "ctest/ctest.h"

enum { PATH_BYTES = 512, NAME_BYTES = 64, OWNER = 0700, WORDS = 6 };

static char folder[PATH_BYTES];
static char tests[PATH_BYTES];
static char program[PATH_BYTES];
static char script[PATH_BYTES];
static char setting[PATH_BYTES];

static bool join(char *path, const char *place, const char *name) {
    int size = snprintf(path, PATH_BYTES, "%s/%s", place, name);
    return size > 0 && size < PATH_BYTES;
}

static bool lay_file(const char *path, const unsigned char *bytes, size_t len) {
    FILE *file = fopen(path, "we");
    if (file == NULL) return false;
    bool whole = fwrite(bytes, 1, len, file) == len;
    return fclose(file) == 0 && whole && chmod(path, OWNER) == 0;
}

static bool name_folder(void) {
    const char *base = getenv("TMPDIR");
    char name[NAME_BYTES];
    int size = snprintf(name, sizeof name, "tools_folder_%ld", (long)getpid());
    if (size <= 0 || !join(folder, base != NULL && base[0] == '/' ? base : "/tmp", name)) return false;
    size = snprintf(setting, PATH_BYTES, "TMPDIR=%s", folder);
    return size > 0 && size < PATH_BYTES;
}

static bool lay_folder(void) {
    if (!name_folder() || mkdir(folder, OWNER) != 0) return false;
    return join(tests, folder, "tests") && join(program, folder, "tools-folder") && join(script, tests, "tools_folder_test.sh") &&
           mkdir(tests, OWNER) == 0 && lay_file(program, factory_tools_folder_script, factory_tools_folder_script_len) &&
           lay_file(script, factory_tools_folder_test_script, factory_tools_folder_test_script_len);
}

static int run_script(char *part) {
    char with[] = "env";
    char shell[] = "bash";
    char *words[WORDS] = {with, setting, shell, script, part, NULL};
    int status = -1;
    pid_t process = fork();
    if (process == 0) {
        (void)execvp(with, words);
        _exit(127);
    }
    return process > 0 && waitpid(process, &status, 0) == process && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void take_away(void) {
    (void)unlink(script);
    (void)unlink(program);
    (void)rmdir(tests);
    (void)rmdir(folder);
}

static void run_part(ctest_t *test, char *part) {
    CHECK(test, lay_folder());
    CHECK_EQ_I64(test, run_script(part), 0);
    take_away();
}

static void a_wrong_list_makes_nothing(ctest_t *test) {
    char part[] = "lists";
    run_part(test, part);
}

static void a_wrong_archive_makes_nothing(ctest_t *test) {
    char part[] = "archives";
    run_part(test, part);
}

static void a_link_that_leads_out_makes_nothing(ctest_t *test) {
    char part[] = "links";
    run_part(test, part);
}

static void the_folder_holds_what_the_list_names(ctest_t *test) {
    char part[] = "folder";
    run_part(test, part);
}

CTEST_SUITE("tools_folder_program", {"a_wrong_list_makes_nothing", a_wrong_list_makes_nothing},
            {"a_wrong_archive_makes_nothing", a_wrong_archive_makes_nothing},
            {"a_link_that_leads_out_makes_nothing", a_link_that_leads_out_makes_nothing},
            {"the_folder_holds_what_the_list_names", the_folder_holds_what_the_list_names})
