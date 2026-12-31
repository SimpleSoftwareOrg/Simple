#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/host/tests/life.h"
#include "apps/demo/host/tests/order_kit.h"
#include "apps/demo/host/tests/steps.h"
#include "ctest/ctest.h"
#include "lib/drv/rootload/rootload.h"
#include "lib/drv/rootsetup/rootsetup.h"

enum { PATH_BYTES = 2000, RESTS_HELD = 30, RESTS_WATCHED = 25 };

static const char PORT_TAKEN[] = "the port is in use";

static const char *path_of(const char *name) {
    static char path[PATH_BYTES];
    (void)snprintf(path, sizeof path, "%s/%s", order_kit_folder, name);
    return path;
}

static bool served_once(void) {
    const order_kit_file one = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    life_rests(ROOTLOAD_REST_MS);
    return order_kit_give(one) && life_start() && life_serves() && life_stop() == 0;
}

static bool waits_because(const char *sentence) {
    if (!steps_begin(life_start_traced()) || !steps_until_said(sentence)) return false;
    return steps_until_rested(RESTS_HELD) && steps_let_go() && strstr(life_words(), "serving http") == NULL;
}

static bool comes_back(void) {
    return life_ended() == ROOT_EXIT_AGAIN && life_start() && life_serves() && life_stop() == 0;
}

static void t_the_port_is_free_again(ctest_t *test) {
    int32_t held;
    CHECK(test, served_once());
    held = life_hold_port();
    CHECK(test, held >= 0 && waits_because(PORT_TAKEN));
    CHECK(test, close(held) == 0 && comes_back());
}

static void t_the_lock_is_free_again(ctest_t *test) {
    int32_t held;
    CHECK(test, served_once());
    held = open(path_of("data/events.raw.lock"), O_RDWR);
    CHECK(test, held >= 0 && flock(held, LOCK_EX | LOCK_NB) == 0);
    CHECK(test, waits_because("another server is already running"));
    CHECK(test, close(held) == 0 && comes_back());
}

static void t_the_credentials_can_be_read_again(ctest_t *test) {
    CHECK(test, served_once() && chmod(path_of("credentials"), 0) == 0);
    CHECK(test, waits_because("cannot read the credentials file"));
    CHECK(test, chmod(path_of("credentials"), S_IRUSR | S_IWUSR) == 0 && comes_back());
}

static void t_a_stop_ends_the_wait(ctest_t *test) {
    int32_t held;
    CHECK(test, served_once());
    held = life_hold_port();
    CHECK(test, held >= 0 && waits_because(PORT_TAKEN));
    CHECK_EQ_I64(test, life_stop(), ROOT_EXIT_AGAIN);
    CHECK_EQ_I64(test, close(held), 0);
}

static bool waits_and_is_freed(void) {
    const int32_t held = life_hold_port();
    return held >= 0 && life_start() && life_said(PORT_TAKEN) && close(held) == 0;
}

static bool rests_on_although_it_is_free(void) {
    const int32_t held = life_hold_port();
    if (held < 0 || !steps_begin(life_start_traced()) || !steps_until_said(PORT_TAKEN) || close(held) != 0) return false;
    return steps_until_rested(RESTS_WATCHED) && steps_let_go() && life_runs();
}

static void t_the_third_wait_is_not_cut_short(ctest_t *test) {
    CHECK(test, served_once());
    CHECK(test, waits_and_is_freed() && comes_back());
    CHECK(test, waits_and_is_freed() && comes_back());
    CHECK(test, rests_on_although_it_is_free());
    CHECK_EQ_I64(test, life_stop(), ROOT_EXIT_AGAIN);
}

CTEST_SUITE("wait",
            {"the_port_is_free_again", t_the_port_is_free_again},
            {"the_lock_is_free_again", t_the_lock_is_free_again},
            {"the_credentials_can_be_read_again", t_the_credentials_can_be_read_again},
            {"a_stop_ends_the_wait", t_a_stop_ends_the_wait},
            {"the_third_wait_is_not_cut_short", t_the_third_wait_is_not_cut_short})
