#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/rootload/src/rootload_internal.h"

enum { FOLDER_KIND = 0040000, FILE_KIND = 0100000, LINK_KIND = 0120000 };

enum { PATH_ROOM = 600, OWN_USER = 1000, OTHER_USER = 1001 };

static char folder[PATH_ROOM];
static rootload load;

static const char DIGEST[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

static const char *path_in(const char *name) {
    static char path[PATH_ROOM * 2];
    (void)snprintf(path, sizeof path, "%s/%s", folder, name);
    return path;
}

static bool made_folder(const char *name) {
    const char *base = getenv("TMPDIR");
    (void)snprintf(folder, sizeof folder, "%s/rootload-%ld-%s", base == NULL ? "." : base, (long)getpid(), name);
    return mkdir(folder, 0700) == 0;
}

static bool put(const char *name, const char *text) {
    FILE *file = fopen(path_in(name), "wb");
    if (file == NULL) return false;
    bool whole = fputs(text, file) >= 0;
    return fclose(file) == 0 && whole;
}

static bool put_order(void) {
    char text[ROOTORDER_TEXT_BYTES * 2];
    (void)snprintf(text, sizeof text, "order 1\nnumber 1\ndigest %s\n", DIGEST);
    return put("order", text);
}

static const char *refusal(bool own_allowed) {
    rootload_place place = {.folder = folder, .own_allowed = own_allowed};
    return rootload_ordered(&load, &place) ? "taken" : load.sentence;
}

static void t_only_a_folder_that_the_program_cannot_change_is_taken(ctest_t *test) {
    static const uint32_t modes[] = {FOLDER_KIND | 0755, FOLDER_KIND | 0775, FOLDER_KIND | 0757, FILE_KIND | 0644, LINK_KIND | 0644};
    static const bool held[] = {true, false, false, true, false};
    rootload_reader reader = {.user = OWN_USER, .owner = OTHER_USER};
    for (size_t index = 0; index < sizeof modes / sizeof modes[0]; index++) {
        struct stat found = {.st_mode = modes[index], .st_uid = OTHER_USER};
        CHECK(test, rootload_is_held(&found, &reader) == held[index]);
        found.st_uid = OWN_USER;
        CHECK(test, !rootload_is_held(&found, &reader));
    }
}

static bool is_held_by(uint32_t user, uint32_t owner, uint32_t of_the_file) {
    const rootload_reader reader = {.user = user, .owner = owner};
    const struct stat found = {.st_mode = FILE_KIND | 0644, .st_uid = of_the_file};
    return rootload_is_held(&found, &reader);
}

static void t_a_file_belongs_to_the_owner_of_the_folder_or_to_root(ctest_t *test) {
    CHECK(test, is_held_by(OWN_USER, OTHER_USER, OTHER_USER) && is_held_by(OWN_USER, OTHER_USER, 0));
    CHECK(test, !is_held_by(OWN_USER, OTHER_USER, OTHER_USER + 1u) && !is_held_by(OWN_USER, 0, OTHER_USER));
    CHECK(test, is_held_by(0, 0, 0) && !is_held_by(0, OTHER_USER, OTHER_USER) && !is_held_by(OWN_USER, OWN_USER, OWN_USER));
}

static void t_a_missing_folder_is_refused(ctest_t *test) {
    (void)snprintf(folder, sizeof folder, "/no/such/folder");
    CHECK_EQ_STR(test, refusal(true), "the folder of the application is missing, or a link");
    CHECK_EQ_STR(test, refusal(false),
                 "on the way to the application, this is missing, is a link, or could be changed by others: /no");
    (void)snprintf(folder, sizeof folder, "no/such/folder");
    CHECK_EQ_STR(test, refusal(false), "the folder of the application needs its whole path, from / on");
}

static void t_a_folder_or_an_order_of_the_program_itself_is_refused(ctest_t *test) {
    CHECK(test, made_folder("own") && put_order());
    CHECK(test, strcmp(refusal(false), "taken") != 0);
    CHECK(test, chmod(path_in("order"), 0666) == 0);
    CHECK_EQ_STR(test, refusal(true), "the order could be changed by this program or by others");
    CHECK(test, !load.may_pass);
    CHECK(test, unlink(path_in("order")) == 0 && rmdir(folder) == 0);
}

static void t_an_order_that_is_missing_or_not_whole_is_refused(ctest_t *test) {
    CHECK(test, made_folder("order"));
    CHECK_EQ_STR(test, refusal(true), "there is no order in the folder of the application");
    CHECK(test, load.may_pass);
    CHECK(test, put("order", "order 1\n"));
    CHECK_EQ_STR(test, refusal(true), "the order is not whole");
    CHECK(test, load.may_pass);
    CHECK(test, unlink(path_in("order")) == 0 && rmdir(folder) == 0);
}

static void t_a_file_that_is_missing_or_another_one_is_refused(ctest_t *test) {
    static const char NAME[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef.so";
    CHECK(test, made_folder("file") && put_order());
    CHECK_EQ_STR(test, refusal(true), "the ordered application is not there: 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef.so");
    CHECK(test, put(NAME, "no program at all"));
    CHECK_EQ_STR(test, refusal(true), "the application is refused: it is not the file of this digest");
    CHECK(test, load.exported == NULL && !rootload_close(&load));
    CHECK(test, chmod(path_in(NAME), 0666) == 0);
    CHECK_EQ_STR(test, refusal(true), "the application could be changed by this program or by others");
    CHECK(test, unlink(path_in(NAME)) == 0 && unlink(path_in("order")) == 0 && rmdir(folder) == 0);
}

static bool refused_until_somebody_changes_it(void) {
    return strcmp(refusal(true), "taken") != 0 && !load.may_pass;
}

static bool refused_for_now(void) {
    return strcmp(refusal(true), "taken") != 0 && load.may_pass;
}

static void t_a_missing_file_may_pass_and_another_one_does_not(ctest_t *test) {
    static const char NAME[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef.so";
    CHECK(test, made_folder("later") && put_order());
    CHECK(test, refused_for_now());
    CHECK(test, put(NAME, "no program at all"));
    CHECK(test, refused_until_somebody_changes_it());
    CHECK(test, unlink(path_in(NAME)) == 0 && unlink(path_in("order")) == 0 && rmdir(folder) == 0);
}

CTEST_SUITE("rootload",
            {"only_a_folder_that_the_program_cannot_change_is_taken", t_only_a_folder_that_the_program_cannot_change_is_taken},
            {"a_file_belongs_to_the_owner_of_the_folder_or_to_root", t_a_file_belongs_to_the_owner_of_the_folder_or_to_root},
            {"a_missing_folder_is_refused", t_a_missing_folder_is_refused},
            {"a_folder_or_an_order_of_the_program_itself_is_refused", t_a_folder_or_an_order_of_the_program_itself_is_refused},
            {"an_order_that_is_missing_or_not_whole_is_refused", t_an_order_that_is_missing_or_not_whole_is_refused},
            {"a_file_that_is_missing_or_another_one_is_refused", t_a_file_that_is_missing_or_another_one_is_refused},
            {"a_missing_file_may_pass_and_another_one_does_not", t_a_missing_file_may_pass_and_another_one_does_not})
