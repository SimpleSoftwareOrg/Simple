#define _DEFAULT_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/ownroom/ownroom.h"

enum { DEEP = 700, WORDS = 1200, LONG_NAME = 200, LONG_DEEP = 30 };

static const char head[] = "room-";
static char base[WORDS];
static char outside[WORDS];
static char kept[WORDS];
static ownroom one;
static ownroom two;

static bool write_at(const char *folder, const char *name) {
    static char path[WORDS * 2];
    (void)snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *file = fopen(path, "wb");
    return file != NULL && fputs("stays", file) >= 0 && fclose(file) == 0;
}

static bool is_there(const char *folder, const char *name) {
    static char path[WORDS * 2];
    struct stat found;
    (void)snprintf(path, sizeof path, "%s/%s", folder, name);
    return lstat(path, &found) == 0;
}

static bool make_at(const char *name) {
    static char path[WORDS * 2];
    (void)snprintf(path, sizeof path, "%s/%s", base, name);
    return mkdir(path, 0700) == 0;
}

static bool drop_at(const char *name) {
    static char path[WORDS * 2];
    (void)snprintf(path, sizeof path, "%s/%s", base, name);
    return rmdir(path) == 0;
}

static bool move_room(const ownroom *room) {
    return rename(room->path, kept) == 0;
}

static void begin(ctest_t *test) {
    const char *named = getenv("TMPDIR");
    (void)snprintf(base, sizeof base, "%s/ownroom.XXXXXX", named != NULL ? named : "/tmp");
    CHECK(test, mkdtemp(base) != NULL);
    (void)snprintf(outside, sizeof outside, "%s/outside", base);
    (void)snprintf(kept, sizeof kept, "%s/room-7-7-7-0", base);
    CHECK(test, make_at("outside") && write_at(outside, "file"));
}

static void finish(ctest_t *test) {
    static char path[WORDS * 2];
    (void)snprintf(path, sizeof path, "%s/file", outside);
    CHECK(test, unlink(path) == 0 && drop_at("outside") && rmdir(base) == 0);
}

static bool begins_in(const char *folder, const char *name) {
    static char path[WORDS * 2];
    (void)snprintf(path, sizeof path, "%s/%s", folder, name);
    return mkdir(path, 0700) == 0;
}

static bool fill(const char *folder) {
    static char path[WORDS * 2];
    (void)snprintf(path, sizeof path, "%s/moved-1/inner", folder);
    if (!begins_in(folder, "moved-1") || !begins_in(folder, "moved-1/inner") || !write_at(path, "file")) return false;
    (void)snprintf(path, sizeof path, "%s/moved-1/link", folder);
    if (symlink(outside, path) != 0) return false;
    (void)snprintf(path, sizeof path, "%s/link", folder);
    return symlink(outside, path) == 0 && write_at(folder, "file");
}

static bool is_empty(const char *folder) {
    return !is_there(folder, "moved-1") && !is_there(folder, "link") && !is_there(folder, "file");
}

static int32_t dig(const char *folder, size_t length, uint32_t deep) {
    static char name[LONG_NAME + 1];
    int32_t fault = -1;
    memset(name, 'd', length);
    name[length] = '\0';
    int32_t here = open(folder, O_RDONLY | O_DIRECTORY);
    for (uint32_t depth = 0; depth < deep && here >= 0; depth++) {
        int32_t next = mkdirat(here, name, 0700) == 0 ? openat(here, name, O_RDONLY | O_DIRECTORY) : -1;
        if (next < 0) fault = errno;
        (void)close(here);
        here = next;
    }
    return here >= 0 && close(here) == 0 ? 0 : fault;
}

static bool is_swapped(const ownroom *room) {
    return fill(room->path) && move_room(room) && symlink(outside, room->path) == 0;
}

static void two_rooms_are_two_folders(ctest_t *test) {
    begin(test);
    CHECK(test, ownroom_open(&one, base, head) && ownroom_open(&two, base, head));
    CHECK(test, strcmp(one.path, two.path) != 0 && is_there(base, two.name));
    CHECK(test, write_at(one.path, "file") && write_at(two.path, "file"));
    ownroom_end(&two);
    CHECK(test, is_there(one.path, "file"));
    ownroom_end(&one);
    finish(test);
}

static void a_room_is_emptied_and_goes_away(ctest_t *test) {
    static char name[OWNROOM_NAME_BYTES];
    begin(test);
    CHECK(test, ownroom_open(&one, base, head) && fill(one.path));
    CHECK(test, ownroom_clear(&one) && is_empty(one.path) && ownroom_stands(&one) && fill(one.path));
    memcpy(name, one.name, sizeof name);
    ownroom_end(&one);
    CHECK(test, !one.is_open && !is_there(base, name));
    finish(test);
}

static void a_room_that_nobody_holds_is_cleared(ctest_t *test) {
    begin(test);
    CHECK(test, make_at("room-7-7-7-0") && fill(kept));
    CHECK_EQ_I64(test, dig(kept, 1u, DEEP), 0);
    CHECK_EQ_I64(test, dig(kept, LONG_NAME, LONG_DEEP), 0);
    CHECK(test, ownroom_open(&one, base, head) && !is_there(base, "room-7-7-7-0"));
    ownroom_end(&one);
    finish(test);
}

static void a_folder_named_like_a_moved_one_is_emptied(ctest_t *test) {
    static char path[WORDS * 2];
    begin(test);
    CHECK(test, ownroom_open(&one, base, head) && begins_in(one.path, "moved-1") && begins_in(one.path, "moved-1/inner"));
    (void)snprintf(path, sizeof path, "%s/moved-1/inner", one.path);
    CHECK(test, write_at(path, "file") && ownroom_clear(&one) && !is_there(one.path, "moved-1"));
    ownroom_end(&one);
    finish(test);
}

static void another_name_stays(ctest_t *test) {
    static const char *const names[] = {
        "room-", "room-2026", "room-7-7-7", "room-7-7-7-", "room-7--7-0", "room-7-7-7-0-1", "room-7-7-7-0a", "a-room-7-7-7-0",
    };
    begin(test);
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) CHECK(test, make_at(names[index]));
    CHECK(test, ownroom_open(&one, base, head));
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) CHECK(test, drop_at(names[index]));
    ownroom_end(&one);
    finish(test);
}

static void a_link_or_a_file_with_the_name_of_a_room_stays(ctest_t *test) {
    begin(test);
    CHECK(test, symlink(outside, kept) == 0 && ownroom_open(&one, base, head));
    CHECK(test, unlink(kept) == 0 && write_at(base, "room-7-7-7-0"));
    ownroom_end(&one);
    CHECK(test, ownroom_open(&one, base, head) && unlink(kept) == 0);
    ownroom_end(&one);
    finish(test);
}

static void a_link_in_the_place_of_the_room_is_not_followed(ctest_t *test) {
    static char path[OWNROOM_PATH_BYTES + 1];
    begin(test);
    CHECK(test, ownroom_open(&one, base, head) && is_swapped(&one) && !ownroom_stands(&one));
    memcpy(path, one.path, sizeof path);
    CHECK(test, ownroom_clear(&one) && is_empty(kept) && fill(kept));
    ownroom_end(&one);
    CHECK(test, drop_at("room-7-7-7-0") && unlink(path) == 0);
    finish(test);
}

static void another_folder_in_the_place_of_the_room_stays(ctest_t *test) {
    static char path[OWNROOM_PATH_BYTES + 1];
    begin(test);
    CHECK(test, ownroom_open(&one, base, head) && move_room(&one) && mkdir(one.path, 0700) == 0);
    CHECK(test, !ownroom_stands(&one));
    memcpy(path, one.path, sizeof path);
    ownroom_end(&one);
    CHECK(test, rmdir(path) == 0 && drop_at("room-7-7-7-0"));
    finish(test);
}

static bool dies_in_its_room(void) {
    int32_t status = 0;
    pid_t child = fork();
    if (child == 0) _exit(ownroom_open(&one, base, head) && fill(one.path) && move_room(&one) ? 0 : 1);
    return child > 0 && waitpid(child, &status, 0) == child && status == 0;
}

static void a_dead_program_frees_its_room(ctest_t *test) {
    begin(test);
    CHECK(test, dies_in_its_room() && is_there(kept, "file"));
    CHECK(test, ownroom_open(&two, base, head) && !is_there(base, "room-7-7-7-0"));
    ownroom_end(&two);
    finish(test);
}

static void a_started_program_does_not_keep_the_lock(ctest_t *test) {
    begin(test);
    CHECK(test, ownroom_open(&one, base, head));
    CHECK(test, fcntl(one.folder, F_GETFD) == FD_CLOEXEC && fcntl(one.base, F_GETFD) == FD_CLOEXEC);
    ownroom_end(&one);
    finish(test);
}

static int32_t next_descriptor(void) {
    int32_t next = open("/dev/null", O_RDONLY);
    (void)close(next);
    return next;
}

static void a_name_that_cannot_be_one_is_refused(ctest_t *test) {
    static char wide[OWNROOM_NAME_BYTES + 1];
    begin(test);
    int32_t before = next_descriptor();
    memset(wide, 'w', OWNROOM_NAME_BYTES);
    CHECK(test, !ownroom_open(&one, base, wide) && !ownroom_open(&one, base, ""));
    CHECK(test, !ownroom_open(&one, base, "outside/room-") && !ownroom_open(&one, base, ".."));
    CHECK_EQ_I64(test, next_descriptor(), before);
    finish(test);
}

static void a_base_that_cannot_be_one_is_refused(ctest_t *test) {
    static char wide[WORDS];
    begin(test);
    int32_t before = next_descriptor();
    size_t used = strlen(base);
    memcpy(wide, base, used);
    for (; used < OWNROOM_PATH_BYTES - 1u; used += 2u) memcpy(wide + used, "/.", 2u);
    CHECK(test, !ownroom_open(&one, wide, head) && !ownroom_open(&one, "/nonexistent/folder", head) && !ownroom_open(&one, ".", head));
    CHECK(test, !one.is_open && !ownroom_clear(&one) && !ownroom_stands(&one));
    ownroom_end(&one);
    CHECK_EQ_I64(test, next_descriptor(), before);
    finish(test);
}

CTEST_SUITE("ownroom", {"two_rooms_are_two_folders", two_rooms_are_two_folders},
            {"a_room_is_emptied_and_goes_away", a_room_is_emptied_and_goes_away},
            {"a_room_that_nobody_holds_is_cleared", a_room_that_nobody_holds_is_cleared},
            {"a_folder_named_like_a_moved_one_is_emptied", a_folder_named_like_a_moved_one_is_emptied},
            {"another_name_stays", another_name_stays},
            {"a_link_or_a_file_with_the_name_of_a_room_stays", a_link_or_a_file_with_the_name_of_a_room_stays},
            {"a_link_in_the_place_of_the_room_is_not_followed", a_link_in_the_place_of_the_room_is_not_followed},
            {"another_folder_in_the_place_of_the_room_stays", another_folder_in_the_place_of_the_room_stays},
            {"a_dead_program_frees_its_room", a_dead_program_frees_its_room},
            {"a_started_program_does_not_keep_the_lock", a_started_program_does_not_keep_the_lock},
            {"a_name_that_cannot_be_one_is_refused", a_name_that_cannot_be_one_is_refused},
            {"a_base_that_cannot_be_one_is_refused", a_base_that_cannot_be_one_is_refused})
