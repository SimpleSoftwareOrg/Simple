#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"
#include "lib/io/reqtime/reqtime.h"

static const int64_t NANOS = 1000;

static reqtime times;
static posix_clock_t clock;
static posix_fs_t folder;
static int64_t micros;

static int64_t read_clock(void *context, int clock_id, int64_t *sec, int64_t *nsec) {
    (void)context;
    *sec = clock_id == POSIX_CLOCK_REALTIME ? PAGESERVE_KIT_NOW : 1;
    micros++;
    *nsec = micros * NANOS;
    return 0;
}

static const posix_clock_sys_t CLOCK = {.gettime = read_clock};

static bool measured_start(void) {
    const reqtime_config config = {.clock = &clock, .files = &folder};
    micros = 0;
    if (!pageserve_kit_start() || !posix_clock_init(&clock, &CLOCK, NULL) || !reqtime_init(&times, &config)) return false;
    plis_times(pageserve_kit_driver.config.listener, reqtime_listen(&times, TIMEROW_PAGE));
    return true;
}

static void page_row(ctest_t *test, uint32_t place, const char *name, uint16_t status) {
    const timerow *row = &times.store.rows[place];
    CHECK(test, place < times.store.held);
    CHECK_EQ_U64(test, row->kind, TIMEROW_PAGE);
    CHECK_EQ_U64(test, row->status, status);
    CHECK(test, core_str_eq((core_str_t){row->name, row->name_bytes}, core_str_from_cstr(name)));
}

static void drained(void) {
    pageserve_kit_turns(4);
    pageserve_kit_wait(PAGESERVE_DRAIN_MS);
    pageserve_kit_turns(4);
}

static void t_a_page_leaves_a_row_with_its_name(ctest_t *test) {
    CHECK(test, measured_start());
    pageserve_kit_asked.page = "nights";
    CHECK(test, pageserve_kit_look("/nights") != NULL);
    pageserve_kit_turns(4);
    CHECK_EQ_U64(test, times.store.held, 1);
    page_row(test, 0, "nights", 200);
    CHECK_EQ_U64(test, times.store.rows[0].ended, TIMEROW_WHOLE);
    CHECK(test, times.store.rows[0].wait_us > 0 && times.store.rows[0].own_us > 0);
}

static void t_a_page_that_failed_has_a_name_too(ctest_t *test) {
    CHECK(test, measured_start());
    pageserve_kit_asked.page = "nights";
    pageserve_kit_asked.ends = PAGESERVE_FAILED;
    CHECK(test, pageserve_kit_look("/nights") != NULL);
    drained();
    page_row(test, 0, "nights", 503);
}

static void t_a_page_that_never_begins_is_no_page_of_the_program(ctest_t *test) {
    CHECK(test, measured_start());
    pageserve_kit_asked.refuses = true;
    CHECK(test, pageserve_kit_look("/someone.s-page") != NULL);
    drained();
    CHECK_EQ_U64(test, times.store.held, 1);
    CHECK(test, times.store.rows[0].status >= 400);
    CHECK(test, times.store.rows[0].name_bytes == 0 || times.store.rows[0].name[0] == 'o');
}

static void t_a_page_that_waits_for_another_tells_its_wait(ctest_t *test) {
    CHECK(test, measured_start());
    pageserve_kit_asked.page = "a";
    pageserve_kit_asked.steps_needed = 20;
    pageserve_kit_open_places(1);
    CHECK(test, pageserve_kit_look("/a") != NULL && pageserve_kit_look("/b") != NULL);
    pageserve_kit_turns(60);
    CHECK_EQ_U64(test, times.store.held, 2);
    CHECK(test, times.store.rows[1].wait_us > times.store.rows[0].wait_us);
}

CTEST_SUITE("pageserve_times", {"a_page_leaves_a_row_with_its_name", t_a_page_leaves_a_row_with_its_name},
            {"a_page_that_failed_has_a_name_too", t_a_page_that_failed_has_a_name_too},
            {"a_page_that_never_begins_is_no_page_of_the_program", t_a_page_that_never_begins_is_no_page_of_the_program},
            {"a_page_that_waits_for_another_tells_its_wait", t_a_page_that_waits_for_another_tells_its_wait})
