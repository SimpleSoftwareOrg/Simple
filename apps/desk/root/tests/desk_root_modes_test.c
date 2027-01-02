#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "lib/io/posix_unix/posix_unix.h"

extern char *mkdtemp(char *template_name);
extern int32_t symlink(const char *target_path, const char *link_path);

typedef struct desk_root_modes_fixture {
    desk_root_kit kit;
    char dir_path[128];
    char socket_path[128];
    char lock_path[128];
    char link_path[128];
} desk_root_modes_fixture;

enum { MODES_BASE_MOST = 80 };
static desk_root_modes_fixture modes_fixture;
static uint32_t modes_say_count;
static bool modes_say_error;
static char modes_say_text[128];

static bool desk_root_modes_join(char *out_path, size_t out_cap, const char *dir_path,
                                 const char *name) {
    int32_t printed = snprintf(out_path, out_cap, "%s/%s", dir_path, name);
    if (printed < 0) return false;
    return (size_t)printed < out_cap;
}

static void desk_root_modes_say(void *context, bool error, core_str_t line) {
    (void)context;
    modes_say_count++;
    modes_say_error = error;
    memset(modes_say_text, 0, sizeof modes_say_text);
    if (line.ptr != NULL && line.len < sizeof modes_say_text) {
        memcpy(modes_say_text, line.ptr, line.len);
    }
}

static const desk_root_world_ops desk_root_modes_world_ops = {
    .open_place = desk_kit_open_place,
    .close_places = desk_kit_close_places,
    .say = desk_root_modes_say,
    .stopping = desk_kit_stopping,
};

static bool desk_root_modes_prepare(void) {
    const char *base = getenv("TMPDIR");
    memset(&modes_fixture, 0, sizeof modes_fixture);
    modes_say_count = 0u;
    modes_say_error = false;
    memset(modes_say_text, 0, sizeof modes_say_text);
    desk_kit_reset(&modes_fixture.kit, 1800000000);
    modes_fixture.kit.world.ctl_stat = desk_root_stat_port();
    modes_fixture.kit.world.ops = &desk_root_modes_world_ops;
    if (base == NULL || strlen(base) > MODES_BASE_MOST) base = "/tmp";
    (void)snprintf(modes_fixture.dir_path, sizeof modes_fixture.dir_path, "%s/dskm.XXXXXX", base);
    if (mkdtemp(modes_fixture.dir_path) == NULL) return false;
    if (!desk_root_modes_join(modes_fixture.socket_path, sizeof modes_fixture.socket_path,
                              modes_fixture.dir_path, "sock")) return false;
    if (!desk_root_modes_join(modes_fixture.lock_path, sizeof modes_fixture.lock_path,
                              modes_fixture.dir_path, "lock")) return false;
    return desk_root_modes_join(modes_fixture.link_path, sizeof modes_fixture.link_path,
                                modes_fixture.dir_path, "link");
}

static void desk_root_modes_cleanup(void) {
    if (modes_fixture.link_path[0] != '\0') (void)unlink(modes_fixture.link_path);
    if (modes_fixture.socket_path[0] != '\0') (void)unlink(modes_fixture.socket_path);
    if (modes_fixture.lock_path[0] != '\0') {
        (void)unlink(modes_fixture.lock_path);
        (void)rmdir(modes_fixture.lock_path);
    }
    if (modes_fixture.dir_path[0] != '\0') (void)rmdir(modes_fixture.dir_path);
}

static bool desk_root_modes_make_socket(const char *path, uint32_t mode) {
    punix_t listener;
    int32_t descs[2];
    int32_t waits[3];
    punix_slots_t slots = {.fds = descs, .wait_fds = waits, .count = 2u};
    if (!punix_init_real(&listener, slots)) return false;
    if (punix_listen(&listener, path, mode) != PUNIX_OK) return false;
    return punix_close(&listener) == PUNIX_OK;
}

static bool desk_root_modes_make_file(const char *path, uint32_t mode) {
    int32_t desc = open(path, O_WRONLY | O_CREAT | O_EXCL, mode);
    if (desc < 0) return false;
    if (close(desc) != 0) return false;
    return chmod(path, mode) == 0;
}

static void desk_root_modes_set_paths(void) {
    modes_fixture.kit.settings.socket_path = core_str_from_cstr(modes_fixture.socket_path);
    modes_fixture.kit.settings.lock_path = core_str_from_cstr(modes_fixture.lock_path);
}

static int32_t desk_root_modes_run(void) {
    modes_fixture.kit.open_place_calls = 0u;
    return desk_root_run(&modes_fixture.kit.world, &modes_fixture.kit.app,
                         &modes_fixture.kit.memory, &modes_fixture.kit.settings);
}

static void desk_root_modes_expect_refusal(ctest_t *test, const char *expected_line) {
    int32_t status = desk_root_modes_run();
    CHECK_EQ_I64(test, status, 1);
    CHECK_EQ_U64(test, modes_fixture.kit.open_place_calls, 0u);
    CHECK_EQ_U64(test, modes_say_count, 1u);
    CHECK(test, modes_say_error);
    CHECK_EQ_STR(test, modes_say_text, expected_line);
}

static void desk_root_modes_expect_start(ctest_t *test) {
    int32_t status = desk_root_modes_run();
    CHECK_EQ_I64(test, status, 0);
    CHECK(test, modes_fixture.kit.open_place_calls > 0u);
    CHECK_EQ_U64(test, modes_say_count, 0u);
}

static void t_desk_root_modes_socket_0660_starts(ctest_t *test) {
    bool ready = desk_root_modes_prepare();
    CHECK(test, ready);
    if (ready) {
        CHECK(test, desk_root_modes_make_socket(modes_fixture.socket_path, 0660u));
        CHECK(test, desk_root_modes_make_file(modes_fixture.lock_path, 0640u));
        desk_root_modes_set_paths();
        desk_root_modes_expect_start(test);
    }
    desk_root_modes_cleanup();
}

static void t_desk_root_modes_socket_0666_refused(ctest_t *test) {
    bool ready = desk_root_modes_prepare();
    CHECK(test, ready);
    if (ready) {
        CHECK(test, desk_root_modes_make_socket(modes_fixture.socket_path, 0666u));
        CHECK(test, desk_root_modes_make_file(modes_fixture.lock_path, 0640u));
        desk_root_modes_set_paths();
        desk_root_modes_expect_refusal(test, "desk_worker: socket open to others");
    }
    desk_root_modes_cleanup();
}

static void t_desk_root_modes_socket_0606_refused(ctest_t *test) {
    bool ready = desk_root_modes_prepare();
    CHECK(test, ready);
    if (ready) {
        CHECK(test, desk_root_modes_make_socket(modes_fixture.socket_path, 0606u));
        CHECK(test, desk_root_modes_make_file(modes_fixture.lock_path, 0640u));
        desk_root_modes_set_paths();
        desk_root_modes_expect_refusal(test, "desk_worker: socket open to others");
    }
    desk_root_modes_cleanup();
}

static void t_desk_root_modes_socket_symlink_refused(ctest_t *test) {
    bool ready = desk_root_modes_prepare();
    CHECK(test, ready);
    if (ready) {
        CHECK(test, desk_root_modes_make_socket(modes_fixture.socket_path, 0660u));
        CHECK(test, desk_root_modes_make_file(modes_fixture.lock_path, 0640u));
        CHECK_EQ_I64(test, symlink(modes_fixture.socket_path, modes_fixture.link_path), 0);
        desk_root_modes_set_paths();
        modes_fixture.kit.settings.socket_path = core_str_from_cstr(modes_fixture.link_path);
        desk_root_modes_expect_refusal(test, "desk_worker: socket symlink");
    }
    desk_root_modes_cleanup();
}

static void t_desk_root_modes_socket_regular_file_refused(ctest_t *test) {
    bool ready = desk_root_modes_prepare();
    CHECK(test, ready);
    if (ready) {
        CHECK(test, desk_root_modes_make_file(modes_fixture.socket_path, 0660u));
        CHECK(test, desk_root_modes_make_file(modes_fixture.lock_path, 0640u));
        desk_root_modes_set_paths();
        desk_root_modes_expect_refusal(test, "desk_worker: socket not a socket");
    }
    desk_root_modes_cleanup();
}

static void t_desk_root_modes_lock_0640_passes(ctest_t *test) {
    bool ready = desk_root_modes_prepare();
    CHECK(test, ready);
    if (ready) {
        CHECK(test, desk_root_modes_make_socket(modes_fixture.socket_path, 0660u));
        CHECK(test, desk_root_modes_make_file(modes_fixture.lock_path, 0640u));
        desk_root_modes_set_paths();
        desk_root_modes_expect_start(test);
    }
    desk_root_modes_cleanup();
}

static void t_desk_root_modes_lock_0646_refused(ctest_t *test) {
    bool ready = desk_root_modes_prepare();
    CHECK(test, ready);
    if (ready) {
        CHECK(test, desk_root_modes_make_socket(modes_fixture.socket_path, 0660u));
        CHECK(test, desk_root_modes_make_file(modes_fixture.lock_path, 0646u));
        desk_root_modes_set_paths();
        desk_root_modes_expect_refusal(test, "desk_worker: lock open to others");
    }
    desk_root_modes_cleanup();
}

static void t_desk_root_modes_lock_0642_refused(ctest_t *test) {
    bool ready = desk_root_modes_prepare();
    CHECK(test, ready);
    if (ready) {
        CHECK(test, desk_root_modes_make_socket(modes_fixture.socket_path, 0660u));
        CHECK(test, desk_root_modes_make_file(modes_fixture.lock_path, 0642u));
        desk_root_modes_set_paths();
        desk_root_modes_expect_refusal(test, "desk_worker: lock open to others");
    }
    desk_root_modes_cleanup();
}

static void t_desk_root_modes_lock_symlink_refused(ctest_t *test) {
    bool ready = desk_root_modes_prepare();
    CHECK(test, ready);
    if (ready) {
        CHECK(test, desk_root_modes_make_socket(modes_fixture.socket_path, 0660u));
        CHECK(test, desk_root_modes_make_file(modes_fixture.lock_path, 0640u));
        CHECK_EQ_I64(test, symlink(modes_fixture.lock_path, modes_fixture.link_path), 0);
        desk_root_modes_set_paths();
        modes_fixture.kit.settings.lock_path = core_str_from_cstr(modes_fixture.link_path);
        desk_root_modes_expect_refusal(test, "desk_worker: lock symlink");
    }
    desk_root_modes_cleanup();
}

static void t_desk_root_modes_lock_directory_refused(ctest_t *test) {
    bool ready = desk_root_modes_prepare();
    CHECK(test, ready);
    if (ready) {
        CHECK(test, desk_root_modes_make_socket(modes_fixture.socket_path, 0660u));
        CHECK_EQ_I64(test, mkdir(modes_fixture.lock_path, 0700u), 0);
        desk_root_modes_set_paths();
        desk_root_modes_expect_refusal(test, "desk_worker: lock not a regular file");
    }
    desk_root_modes_cleanup();
}

static void t_desk_root_modes_missing_socket_path_starts(ctest_t *test) {
    bool ready = desk_root_modes_prepare();
    CHECK(test, ready);
    if (ready) {
        CHECK(test, desk_root_modes_make_file(modes_fixture.lock_path, 0640u));
        desk_root_modes_set_paths();
        desk_root_modes_expect_start(test);
    }
    desk_root_modes_cleanup();
}

static void t_desk_root_modes_missing_lock_path_starts(ctest_t *test) {
    bool ready = desk_root_modes_prepare();
    CHECK(test, ready);
    if (ready) {
        CHECK(test, desk_root_modes_make_socket(modes_fixture.socket_path, 0660u));
        desk_root_modes_set_paths();
        desk_root_modes_expect_start(test);
    }
    desk_root_modes_cleanup();
}

static void t_desk_root_modes_stat_probe_kinds_pinned(ctest_t *test) {
    bool ready = desk_root_modes_prepare();
    CHECK(test, ready);
    if (ready) {
        desk_ctl_stat_info info;
        desk_ctl_stat_port port = desk_root_stat_port();
        char absent_path[128];
        CHECK(test, desk_root_modes_make_socket(modes_fixture.socket_path, 0660u));
        CHECK(test, desk_root_modes_make_file(modes_fixture.lock_path, 0640u));
        CHECK_EQ_I64(test, symlink(modes_fixture.socket_path, modes_fixture.link_path), 0);
        CHECK(test, desk_root_modes_join(absent_path, sizeof absent_path,
                                         modes_fixture.dir_path, "absent"));
        CHECK(test, port.ops != NULL && port.ops->probe != NULL);
        CHECK_EQ_I64(test, port.ops->probe(port.context, absent_path, &info), 0);
        CHECK_EQ_I64(test, port.ops->probe(port.context, modes_fixture.lock_path, &info), 1);
        CHECK_EQ_I64(test, port.ops->probe(port.context, modes_fixture.dir_path, &info), 2);
        CHECK_EQ_I64(test, port.ops->probe(port.context, modes_fixture.link_path, &info), 3);
        CHECK_EQ_I64(test, port.ops->probe(port.context, modes_fixture.socket_path, &info), 7);
        CHECK_EQ_U64(test, info.mode, 0660u);
    }
    desk_root_modes_cleanup();
}

CTEST_SUITE("desk_root_modes",
            {"desk_root_modes_socket_0660_starts", t_desk_root_modes_socket_0660_starts},
            {"desk_root_modes_socket_0666_refused", t_desk_root_modes_socket_0666_refused},
            {"desk_root_modes_socket_0606_refused", t_desk_root_modes_socket_0606_refused},
            {"desk_root_modes_socket_symlink_refused", t_desk_root_modes_socket_symlink_refused},
            {"desk_root_modes_socket_regular_file_refused", t_desk_root_modes_socket_regular_file_refused},
            {"desk_root_modes_lock_0640_passes", t_desk_root_modes_lock_0640_passes},
            {"desk_root_modes_lock_0646_refused", t_desk_root_modes_lock_0646_refused},
            {"desk_root_modes_lock_0642_refused", t_desk_root_modes_lock_0642_refused},
            {"desk_root_modes_lock_symlink_refused", t_desk_root_modes_lock_symlink_refused},
            {"desk_root_modes_lock_directory_refused", t_desk_root_modes_lock_directory_refused},
            {"desk_root_modes_missing_socket_path_starts", t_desk_root_modes_missing_socket_path_starts},
            {"desk_root_modes_missing_lock_path_starts", t_desk_root_modes_missing_lock_path_starts},
            {"desk_root_modes_stat_probe_kinds_pinned", t_desk_root_modes_stat_probe_kinds_pinned})
