#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/tailcopy/src/tailcopy_internal.h"
#include "lib/drv/tailcopy/tailcopy.h"

extern int symlink(const char *target, const char *path);

static char root_dir[256];
static char sub_dir[320];
static char link_dir[320];
static char file_path[384];
static unsigned char work_buf[128];

static void make_root(const char *label) {
    const char *base = getenv("TMPDIR");
    const char *top = base != NULL && base[0] == '/' ? base : "/tmp";
    (void)snprintf(root_dir, sizeof root_dir, "%s/tailcopy_%s_%d", top, label, (int)getpid());
    (void)snprintf(sub_dir, sizeof sub_dir, "%s/sub", root_dir);
    (void)snprintf(link_dir, sizeof link_dir, "%s/lnk", root_dir);
}

static void mk_file(const char *path, const char *text) {
    FILE *file = fopen(path, "we");
    if (file != NULL) {
        (void)fputs(text, file);
        (void)fclose(file);
    }
}

static void t_see_append_read_sync_and_remove(ctest_t *test) {
    tailcopy_mark mark = {0};
    tailcopy_spot spot;
    unsigned char data[6] = {'h', 'e', 'l', 'l', 'o', '!'};
    tailcopy_piece piece = {.place = 0, .bytes = data, .count = 6u};
    int32_t root_fd;
    make_root("rw");
    (void)mkdir(root_dir, 0700);
    root_fd = open(root_dir, O_RDONLY | __O_DIRECTORY | __O_NOFOLLOW | __O_CLOEXEC);
    CHECK(test, root_fd >= 0);
    spot = (tailcopy_spot){.path = core_str_from_cstr("a/b"), .folder = root_fd};
    CHECK_EQ_I64(test, tailcopy_sys_libc.append(NULL, &spot, &piece), 6);
    CHECK_EQ_I64(test, tailcopy_sys_libc.sync(NULL, &spot, true), 0);
    CHECK_EQ_I64(test, tailcopy_sys_libc.see(NULL, &spot, &mark), 0);
    CHECK(test, mark.plain && mark.size == 6u);
    CHECK(test, mark.device != 0u);
    piece.bytes = work_buf;
    CHECK_EQ_I64(test, tailcopy_sys_libc.read(NULL, &spot, &piece), 6);
    CHECK(test, memcmp(work_buf, "hello!", 6u) == 0);
    piece.place = 2u;
    CHECK_EQ_I64(test, tailcopy_sys_libc.append(NULL, &spot, &piece), -EINVAL);
    CHECK_EQ_I64(test, tailcopy_sys_libc.remove(NULL, &spot), 0);
    CHECK_EQ_I64(test, tailcopy_sys_libc.see(NULL, &spot, &mark), -ENOENT);
    (void)close(root_fd);
    (void)snprintf(file_path, sizeof file_path, "%s/a", root_dir);
    (void)rmdir(file_path);
    (void)rmdir(root_dir);
}

static void t_links_are_never_followed(ctest_t *test) {
    tailcopy_mark mark = {0};
    tailcopy_spot spot;
    int32_t root_fd;
    make_root("link");
    (void)mkdir(root_dir, 0700);
    (void)mkdir(sub_dir, 0700);
    CHECK(test, symlink(sub_dir, link_dir) == 0);
    (void)snprintf(file_path, sizeof file_path, "%s/real", sub_dir);
    mk_file(file_path, "x");
    (void)snprintf(file_path, sizeof file_path, "%s/slnk", root_dir);
    CHECK(test, symlink("sub/real", file_path) == 0);
    root_fd = open(root_dir, O_RDONLY | __O_DIRECTORY | __O_NOFOLLOW | __O_CLOEXEC);
    spot = (tailcopy_spot){.path = core_str_from_cstr("lnk/real"), .folder = root_fd};
    CHECK(test, tailcopy_sys_libc.see(NULL, &spot, &mark) == -ELOOP || tailcopy_sys_libc.see(NULL, &spot, &mark) == -ENOTDIR);
    spot.path = core_str_from_cstr("slnk");
    CHECK_EQ_I64(test, tailcopy_sys_libc.see(NULL, &spot, &mark), 0);
    CHECK(test, !mark.plain);
    CHECK_EQ_I64(test, tailcopy_sys_libc.remove(NULL, &spot), -ELOOP);
    (void)close(root_fd);
    (void)unlink(file_path);
    (void)unlink(link_dir);
    (void)snprintf(file_path, sizeof file_path, "%s/real", sub_dir);
    (void)unlink(file_path);
    (void)rmdir(sub_dir);
    (void)rmdir(root_dir);
}

static void newest_clean(const char *const names[5]) {
    for (size_t idx = 0; idx < 5u; idx++) {
        (void)snprintf(file_path, sizeof file_path, "%s/%s", root_dir, names[idx]);
        (void)unlink(file_path);
    }
    (void)snprintf(file_path, sizeof file_path, "%s/talk~77/inner", root_dir);
    (void)unlink(file_path);
    (void)snprintf(file_path, sizeof file_path, "%s/talk~77", root_dir);
    (void)rmdir(file_path);
    (void)snprintf(file_path, sizeof file_path, "%s/talk~88", root_dir);
    (void)unlink(file_path);
    (void)rmdir(root_dir);
}

static void t_newest_ignores_folders_links_and_bad_names(ctest_t *test) {
    static const char *const names[] = {"talk~2", "talk~10", "talk~x", "talk~02", "talkative~99"};
    uint32_t found[2] = {0, 0};
    int32_t root_fd;
    tailcopy_spot spot;
    make_root("new");
    (void)mkdir(root_dir, 0700);
    for (size_t idx = 0; idx < 5u; idx++) {
        (void)snprintf(file_path, sizeof file_path, "%s/%s", root_dir, names[idx]);
        mk_file(file_path, "x");
    }
    (void)snprintf(file_path, sizeof file_path, "%s/talk~77", root_dir);
    (void)mkdir(file_path, 0700);
    (void)snprintf(file_path, sizeof file_path, "%s/talk~77/inner", root_dir);
    mk_file(file_path, "x");
    (void)snprintf(file_path, sizeof file_path, "%s/talk~88", root_dir);
    CHECK(test, symlink("talk~2", file_path) == 0);
    root_fd = open(root_dir, O_RDONLY | __O_DIRECTORY | __O_NOFOLLOW | __O_CLOEXEC);
    spot = (tailcopy_spot){.path = core_str_from_cstr("talk"), .folder = root_fd};
    CHECK_EQ_I64(test, tailcopy_sys_libc.newest(NULL, &spot, found), 0);
    CHECK_EQ_U64(test, found[0], 10u);
    CHECK_EQ_U64(test, found[1], 2u);
    (void)close(root_fd);
    newest_clean(names);
}

static void inside_clean(const char *deep) {
    (void)unlink(link_dir);
    (void)rmdir(deep);
    (void)rmdir(file_path);
    (void)rmdir(sub_dir);
    (void)rmdir(root_dir);
}

static void t_inside_detects_direct_deep_and_link(ctest_t *test) {
    char deep[384];
    int32_t root_fd;
    int32_t sub_fd;
    int32_t lnk_fd;
    int32_t deep_fd;
    make_root("in");
    (void)mkdir(root_dir, 0700);
    (void)mkdir(sub_dir, 0700);
    (void)snprintf(file_path, sizeof file_path, "%s/mid", sub_dir);
    (void)mkdir(file_path, 0700);
    (void)snprintf(deep, sizeof deep, "%s/leaf", file_path);
    (void)mkdir(deep, 0700);
    CHECK(test, symlink(deep, link_dir) == 0);
    root_fd = open(root_dir, O_RDONLY | __O_DIRECTORY | __O_NOFOLLOW | __O_CLOEXEC);
    sub_fd = open(sub_dir, O_RDONLY | __O_DIRECTORY | __O_NOFOLLOW | __O_CLOEXEC);
    deep_fd = open(deep, O_RDONLY | __O_DIRECTORY | __O_NOFOLLOW | __O_CLOEXEC);
    lnk_fd = open(link_dir, O_RDONLY | __O_DIRECTORY | __O_CLOEXEC);
    CHECK_EQ_I64(test, tailcopy_sys_libc.inside(NULL, root_fd, root_fd), 1);
    CHECK_EQ_I64(test, tailcopy_sys_libc.inside(NULL, deep_fd, root_fd), 1);
    CHECK_EQ_I64(test, tailcopy_sys_libc.inside(NULL, lnk_fd, root_fd), 1);
    CHECK_EQ_I64(test, tailcopy_sys_libc.inside(NULL, root_fd, sub_fd), 0);
    (void)close(root_fd);
    (void)close(sub_fd);
    (void)close(deep_fd);
    (void)close(lnk_fd);
    inside_clean(deep);
}

static tailcopy way_copy;
static uint32_t way_dropped;

static bool way_send(void *context, uint32_t machine, const unsigned char *frame, uint32_t length) {
    (void)context;
    (void)machine;
    return frame != NULL && length > 0u;
}

static void way_tell(void *context, tailcopy_says what, core_str_t name, uint32_t machine) {
    (void)context;
    if (what == TAILCOPY_SAYS_DROPPED && machine == 1u && name.len > 0u) way_dropped++;
}

static const tailcopy_ops way_ops = {way_send, way_tell};

static void way_drop(ctest_t *test) {
    tailcopy_set set = {.name = core_str_from_cstr("sessions")};
    tailcopy_config cfg = {.ops = &way_ops, .sys = &tailcopy_sys_libc, .sets = &set, .set_count = 1u, .machine = 1u};
    (void)snprintf(file_path, sizeof file_path, "%s/set", root_dir);
    set.folder = open(file_path, O_RDONLY | __O_DIRECTORY | __O_CLOEXEC);
    (void)snprintf(file_path, sizeof file_path, "%s/copies", root_dir);
    cfg.copies = open(file_path, O_RDONLY | __O_DIRECTORY | __O_CLOEXEC);
    way_dropped = 0;
    CHECK_EQ_I64(test, tailcopy_init(&way_copy, &cfg, 1000u), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_drop(&way_copy, core_str_from_cstr("sessions/1/run/a"), 1000u), TAILCOPY_OK);
    for (uint64_t now = 1000u; now < 21000u; now += 1000u) (void)tailcopy_turn(&way_copy, now, 100u);
    CHECK_EQ_U64(test, way_dropped, 1u);
    (void)close(set.folder);
    (void)close(cfg.copies);
}

static void way_folder(const char *name, bool make) {
    (void)snprintf(file_path, sizeof file_path, "%s/%s", root_dir, name);
    if (make) (void)mkdir(file_path, 0700);
    else (void)rmdir(file_path);
}

static void t_a_drop_ends_when_a_folder_on_the_way_is_none(ctest_t *test) {
    struct stat status;
    make_root("way");
    (void)mkdir(root_dir, 0700);
    way_folder("set", true);
    way_folder("copies", true);
    (void)mkdir(sub_dir, 0700);
    (void)snprintf(file_path, sizeof file_path, "%s/a", sub_dir);
    mk_file(file_path, "archived");
    (void)snprintf(link_dir, sizeof link_dir, "%s/set/run", root_dir);
    CHECK(test, symlink(sub_dir, link_dir) == 0);
    way_drop(test);
    (void)unlink(link_dir);
    mk_file(link_dir, "plain");
    way_drop(test);
    CHECK(test, stat(link_dir, &status) == 0);
    (void)unlink(link_dir);
    (void)snprintf(file_path, sizeof file_path, "%s/a", sub_dir);
    CHECK(test, stat(file_path, &status) == 0);
    (void)unlink(file_path);
    (void)rmdir(sub_dir);
    way_folder("copies", false);
    way_folder("set", false);
    (void)rmdir(root_dir);
}

static void t_format_gen_refuses_too_long_length(ctest_t *test) {
    char out[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1];
    core_str_t valid = core_str_from_cstr("sessions/1/a");
    core_str_t wrapped = {.ptr = "sessions/1/a", .len = (size_t)UINT32_MAX + 6u};
    CHECK_EQ_U64(test, tailcopy_format_gen(out, wrapped, 1u), 0u);
    CHECK_EQ_U64(test, tailcopy_format_gen(out, (core_str_t){valid.ptr, TAILCOPY_NAME_MOST + 1u}, 1u), 0u);
    CHECK_EQ_U64(test, tailcopy_format_gen(out, valid, 0u), 0u);
    CHECK_EQ_U64(test, tailcopy_format_gen(out, valid, 7u), 14u);
    CHECK(test, strcmp(out, "sessions/1/a~7") == 0);
}

static void t_copy_spot_refuses_empty_formatted_name(ctest_t *test) {
    static tailcopy copy = {.config = {.copies = 3}};
    char out[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1];
    tailcopy_mark mark = {0};
    core_str_t valid = core_str_from_cstr("sessions/1/a");
    core_str_t wrapped = {.ptr = "sessions/1/a", .len = (size_t)UINT32_MAX + 6u};
    tailcopy_spot spot = tailcopy_copy_spot(&copy, out, wrapped, 1u);
    CHECK(test, spot.path.len == 0u && spot.folder == -1);
    CHECK_EQ_I64(test, tailcopy_sys_libc.see(NULL, &spot, &mark), -EBADF);
    spot = tailcopy_copy_spot(&copy, out, valid, 0u);
    CHECK(test, spot.path.len == 0u && spot.folder == -1);
    CHECK_EQ_I64(test, tailcopy_sys_libc.see(NULL, &spot, &mark), -EBADF);
}

CTEST_SUITE("tailcopy_real",
            {"see_append_read_sync_and_remove", t_see_append_read_sync_and_remove},
            {"links_are_never_followed", t_links_are_never_followed},
            {"newest_ignores_folders_links_and_bad_names", t_newest_ignores_folders_links_and_bad_names},
            {"inside_detects_direct_deep_and_link", t_inside_detects_direct_deep_and_link},
            {"a_drop_ends_when_a_folder_on_the_way_is_none", t_a_drop_ends_when_a_folder_on_the_way_is_none},
            {"format_gen_refuses_too_long_length", t_format_gen_refuses_too_long_length},
            {"copy_spot_refuses_empty_formatted_name", t_copy_spot_refuses_empty_formatted_name})
