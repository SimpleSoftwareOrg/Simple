#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_flock/posix_flock.h"

enum { FAKE_DESCRIPTOR = 0, NEVER = 1000 };

typedef struct fake_world {
    uint64_t now;
    int64_t failure;
    int32_t busy;
    int32_t tries;
    int32_t opened;
    int32_t closed;
} fake_world;

static fake_world world;
static pflock lock;

static int64_t fake_open(void *context, const char *path) {
    fake_world *self = context;
    self->opened += strcmp(path, "/box/.hold") == 0 ? 1 : 0;
    return FAKE_DESCRIPTOR;
}

static int64_t fake_lock(void *context, int32_t descriptor) {
    fake_world *self = context;
    self->tries++;
    if (descriptor != FAKE_DESCRIPTOR || self->failure != 0) {
        return self->failure != 0 ? self->failure : -EBADF;
    }
    return self->tries > self->busy ? 0 : -EWOULDBLOCK;
}

static void fake_close(void *context, int32_t descriptor) {
    fake_world *self = context;
    self->closed += descriptor == FAKE_DESCRIPTOR ? 1 : 0;
}

static uint64_t fake_now(void *context) {
    const fake_world *self = context;
    return self->now;
}

static void fake_pause(void *context, uint64_t milliseconds) {
    fake_world *self = context;
    self->now += milliseconds;
}

static const pflock_sys fake_sys = {
    .open = fake_open, .lock = fake_lock, .close = fake_close, .now_ms = fake_now, .pause = fake_pause};

static ports_lock_t fresh_port(ctest_t *test, int32_t busy) {
    world = (fake_world){.now = 1000, .busy = busy};
    CHECK(test, pflock_init(&lock, &fake_sys, &world));
    return pflock_port(&lock);
}

static ports_lock_err_t take(ports_lock_t port, uint64_t deadline_ms) {
    return port.ops->acquire(port.ctx, core_str_from_cstr("/box/.hold"), deadline_ms);
}

static void t_a_deadline_is_kept(ctest_t *test) {
    static const uint64_t passed[] = {1, 999, 1000};
    for (size_t index = 0; index < sizeof passed / sizeof passed[0]; index++) {
        ports_lock_t port = fresh_port(test, NEVER);
        CHECK_EQ_I64(test, take(port, passed[index]), PORTS_LOCK_E_BUSY);
        CHECK_EQ_I64(test, world.tries, 1);
        CHECK_EQ_U64(test, world.now, 1000);
        CHECK_EQ_I64(test, world.closed, 1);
        CHECK(test, !port.ops->held(port.ctx));
    }
    ports_lock_t port = fresh_port(test, NEVER);
    CHECK_EQ_I64(test, take(port, 1050), PORTS_LOCK_E_BUSY);
    CHECK_EQ_U64(test, world.now, 1050);
    CHECK_EQ_I64(test, world.tries, 6);
    port = fresh_port(test, NEVER);
    CHECK_EQ_I64(test, take(port, 1013), PORTS_LOCK_E_BUSY);
    CHECK_EQ_U64(test, world.now, 1013);
    CHECK_EQ_I64(test, world.tries, 3);
}

static void t_a_lock_freed_before_the_deadline_is_taken(ctest_t *test) {
    ports_lock_t port = fresh_port(test, 5);
    CHECK_EQ_I64(test, take(port, 1050), PORTS_LOCK_OK);
    CHECK_EQ_U64(test, world.now, 1050);
    CHECK_EQ_I64(test, world.opened, 1);
    CHECK_EQ_I64(test, world.closed, 0);
    CHECK_EQ_I64(test, port.ops->release(port.ctx), PORTS_LOCK_OK);
    CHECK_EQ_I64(test, world.closed, 1);
    port = fresh_port(test, 200);
    CHECK_EQ_I64(test, take(port, PORTS_NO_DEADLINE), PORTS_LOCK_OK);
    CHECK_EQ_U64(test, world.now, 3000);
}

static void t_a_failed_call_is_no_contention(ctest_t *test) {
    ports_lock_t port = fresh_port(test, 0);
    world.failure = -ENOLCK;
    CHECK_EQ_I64(test, take(port, PORTS_NO_DEADLINE), PORTS_LOCK_E_ERROR);
    CHECK_EQ_I64(test, world.tries, 1);
    CHECK_EQ_I64(test, world.closed, 1);
    CHECK(test, !port.ops->held(port.ctx));
}

static void t_a_table_with_a_hole_is_refused(ctest_t *test) {
    static pflock_sys holed;
    holed = fake_sys;
    CHECK(test, !pflock_init(NULL, &fake_sys, &world));
    CHECK(test, !pflock_init(&lock, NULL, &world));
    holed.pause = NULL;
    CHECK(test, !pflock_init(&lock, &holed, &world));
}

CTEST_SUITE("posix_flock_steps",
            {"a_deadline_is_kept", t_a_deadline_is_kept},
            {"a_lock_freed_before_the_deadline_is_taken", t_a_lock_freed_before_the_deadline_is_taken},
            {"a_failed_call_is_no_contention", t_a_failed_call_is_no_contention},
            {"a_table_with_a_hole_is_refused", t_a_table_with_a_hole_is_refused})
