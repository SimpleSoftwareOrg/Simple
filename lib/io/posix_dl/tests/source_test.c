#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_dl/posix_dl.h"
#include "lib/io/posix_dl/tests/dl_kit.h"
#include "lib/io/posix_dl/tests/part.h"

typedef struct source_room {
    char path[256];
    int32_t folder;
} source_room;

static source_room room;

static bool written(const char *name, dl_kit_part part) {
    int file = openat(room.folder, name, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    bool good = file >= 0 && dl_kit_rewrite(file, part);
    if (file >= 0) dl_kit_shut(file);
    return good;
}

static bool room_made(void) {
    const char *base = getenv("TMPDIR");
    (void)snprintf(room.path, sizeof room.path, "%s/posix-dl-XXXXXX", base != NULL ? base : "/tmp");
    room.folder = mkdtemp(room.path) == NULL ? -1 : open(room.path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    return room.folder >= 0 && mkdirat(room.folder, "deep", 0700) == 0 && mkfifoat(room.folder, "pipe", 0600) == 0 &&
           written("part", dl_kit_add()) && symlinkat("part", room.folder, "link") == 0 &&
           symlinkat("nowhere", room.folder, "lost") == 0;
}

static void room_gone(ctest_t *test) {
    static const char *const names[] = {"part", "link", "lost", "pipe"};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) CHECK(test, unlinkat(room.folder, names[index], 0) == 0);
    CHECK(test, unlinkat(room.folder, "deep", AT_REMOVEDIR) == 0);
    dl_kit_shut(room.folder);
    CHECK(test, rmdir(room.path) == 0);
}

static pdl_result opened(pdl_file *file, const char *name) {
    dl_kit_order asked;
    int32_t source = pdl_source(room.folder, name);
    if (source < 0) return PDL_ARG;
    dl_kit_ask(&asked, source, dl_kit_add());
    pdl_result result = pdl_open(file, &asked.order);
    dl_kit_shut(source);
    return result;
}

static void t_a_file_of_the_folder_is_opened(ctest_t *test) {
    pdl_file file;
    CHECK(test, room_made());
    CHECK_EQ_U64(test, opened(&file, "part"), PDL_OK);
    const part_table *table = file.exported;
    CHECK_EQ_I64(test, table == NULL ? -1 : table->join(4, 5), 9);
    CHECK_EQ_U64(test, pdl_close(&file), PDL_OK);
    room_gone(test);
}

static void t_a_link_is_refused_although_it_leads_to_the_ordered_file(ctest_t *test) {
    CHECK(test, room_made());
    CHECK_EQ_I64(test, pdl_source(room.folder, "link"), -1);
    CHECK_EQ_I64(test, pdl_source(room.folder, "lost"), -1);
    room_gone(test);
}

static void t_what_is_no_plain_file_is_refused(ctest_t *test) {
    pdl_file file;
    CHECK(test, room_made());
    CHECK_EQ_U64(test, opened(&file, "deep"), PDL_COPY);
    CHECK_EQ_U64(test, opened(&file, "pipe"), PDL_COPY);
    CHECK_EQ_U64(test, opened(&file, "absent"), PDL_ARG);
    room_gone(test);
}

static void t_a_name_leads_to_no_other_folder(ctest_t *test) {
    static const char *const names[] = {"deep/../part", "/part", "./part", "part/", ""};
    CHECK(test, room_made());
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) CHECK_EQ_I64(test, pdl_source(room.folder, names[index]), -1);
    CHECK_EQ_I64(test, pdl_source(room.folder, NULL), -1);
    CHECK_EQ_I64(test, pdl_source(-1, "part"), -1);
    CHECK_EQ_I64(test, pdl_source(AT_FDCWD, "part"), -1);
    room_gone(test);
}

static bool leads_to_the_folder(const char *path) {
    int32_t folder = pdl_folder(path);
    if (folder < 0) return false;
    dl_kit_shut(folder);
    return true;
}

static void t_a_folder_is_opened_but_no_link_to_one(ctest_t *test) {
    char link[272];
    CHECK(test, room_made());
    (void)snprintf(link, sizeof link, "%s-link", room.path);
    CHECK(test, symlink(room.path, link) == 0);
    CHECK(test, leads_to_the_folder(room.path));
    CHECK(test, !leads_to_the_folder(link) && !leads_to_the_folder("/no/such/folder") && !leads_to_the_folder("/proc/self/maps"));
    CHECK(test, !leads_to_the_folder(NULL));
    CHECK(test, unlink(link) == 0);
    room_gone(test);
}

static const char *with(const char *end) {
    static char path[288];
    (void)snprintf(path, sizeof path, "%s%s", room.path, end);
    return path;
}

static void t_an_end_that_would_follow_a_link_is_refused(ctest_t *test) {
    static const char *const ends[] = {"-link/", "-link/.", "-link/..", "-link//", "-link/./"};
    CHECK(test, room_made());
    CHECK(test, symlink(room.path, with("-link")) == 0);
    for (size_t index = 0; index < sizeof ends / sizeof ends[0]; index++) CHECK(test, !leads_to_the_folder(with(ends[index])));
    CHECK(test, unlink(with("-link")) == 0);
    room_gone(test);
}

static void t_a_name_that_begins_with_a_dot_and_the_root_are_taken(ctest_t *test) {
    CHECK(test, room_made());
    CHECK(test, mkdir(with("/.deep"), 0700) == 0);
    CHECK(test, leads_to_the_folder(with("/.deep")));
    CHECK(test, rmdir(with("/.deep")) == 0);
    CHECK(test, leads_to_the_folder("/"));
    CHECK(test, !leads_to_the_folder("."));
    room_gone(test);
}

static void t_a_step_goes_into_a_folder_only(ctest_t *test) {
    static const char *const bad[] = {"part", "link", "lost", "pipe", "none", "..", ".", "deep/", "/", ""};
    CHECK(test, room_made());
    int32_t deep = pdl_step(room.folder, "deep");
    CHECK(test, deep >= 0);
    if (deep >= 0) dl_kit_shut(deep);
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK_EQ_I64(test, pdl_step(room.folder, bad[index]), -1);
    CHECK_EQ_I64(test, pdl_step(room.folder, NULL), -1);
    CHECK_EQ_I64(test, pdl_step(-1, "deep"), -1);
    room_gone(test);
}

CTEST_SUITE("source", {"a_file_of_the_folder_is_opened", t_a_file_of_the_folder_is_opened},
            {"a_link_is_refused_although_it_leads_to_the_ordered_file", t_a_link_is_refused_although_it_leads_to_the_ordered_file},
            {"what_is_no_plain_file_is_refused", t_what_is_no_plain_file_is_refused},
            {"a_name_leads_to_no_other_folder", t_a_name_leads_to_no_other_folder},
            {"a_folder_is_opened_but_no_link_to_one", t_a_folder_is_opened_but_no_link_to_one},
            {"an_end_that_would_follow_a_link_is_refused", t_an_end_that_would_follow_a_link_is_refused},
            {"a_name_that_begins_with_a_dot_and_the_root_are_taken", t_a_name_that_begins_with_a_dot_and_the_root_are_taken},
            {"a_step_goes_into_a_folder_only", t_a_step_goes_into_a_folder_only})
