#include "ctest/ctest.h"
#include "lib/drv/roottimes/src/roottimes_internal.h"

enum { HANDLE = 2 };

static root_memory memory;
static posix_clock_t clock;
static posix_fs_t folder;
static int64_t micros;

static int64_t read_clock(void *context, int clock_id, int64_t *sec, int64_t *nsec) {
    (void)context;
    (void)clock_id;
    *sec = micros;
    *nsec = 0;
    return 0;
}

static const posix_clock_sys_t CLOCK = {.gettime = read_clock};

static bool press_working(void) {
    const reqtime_config config = {.clock = &clock, .files = &folder};
    pageserve_slot *slot = &memory.pages.server.slots[HANDLE];
    micros = 1;
    if (!posix_clock_init(&clock, &CLOCK, NULL) || !reqtime_init(&memory.times.times, &config)) return false;
    memory.times.pages = reqtime_listen(&memory.times.times, TIMEROW_PAGE);
    memory.pages.listening = true;
    slot->press = true;
    slot->phase = PAGESERVE_WORKING;
    slot->order = 1;
    slot->place = 0;
    memory.pages.server.press_rooms[0].parsed.tap_len = 0;
    reqtime_accepted(memory.times.pages, HANDLE);
    reqtime_taken(memory.times.pages, HANDLE, core_str_from_cstr("POST /press HTTP/1.1\r\n\r\n"));
    return true;
}

static void t_a_press_gets_its_name_and_the_start_of_its_turn(ctest_t *test) {
    const timerow *row = &memory.times.times.store.rows[0];
    CHECK(test, press_working());
    micros = 3;
    reqtime_turn_begin(&memory.times.times);
    micros = 7;
    root_times_note_presses(&memory);
    micros = 9;
    root_times_note_presses(&memory);
    reqtime_closing(memory.times.pages, HANDLE);
    CHECK_EQ_U64(test, memory.times.times.store.held, 1);
    CHECK_EQ_U64(test, row->kind, TIMEROW_PRESS);
    CHECK_EQ_MEM(test, row->name, row->name_bytes, "other", 5);
    CHECK_EQ_U64(test, row->wait_us, 2000000);
    CHECK_EQ_U64(test, row->own_us, 6000000);
    CHECK_EQ_U64(test, memory.times.noted[HANDLE], 1);
}

CTEST_SUITE("roottimes_press", {"a_press_gets_its_name_and_the_start_of_its_turn", t_a_press_gets_its_name_and_the_start_of_its_turn})
