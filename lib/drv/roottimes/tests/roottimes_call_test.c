#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/roottimes/src/roottimes_internal.h"
#include "lib/mod/http/catalog/http_catalog.h"

enum { HANDLE = 3, SYSTEM = 1, RECEIVED = 70, ROOM = 256 };

static const uint64_t CONN = 7;
static const char ASKED[] = "{\"method\":\"tools/list\"}";
static const char PATH[] = "/mcp";

static root_memory memory;
static posix_clock_t clock;
static posix_fs_t folder;

static int64_t read_clock(void *context, int clock_id, int64_t *sec, int64_t *nsec) {
    (void)context;
    (void)clock_id;
    *sec = 1;
    *nsec = 0;
    return 0;
}

static const posix_clock_sys_t CLOCK = {.gettime = read_clock};

static bool call_waiting(void) {
    const reqtime_config config = {.clock = &clock, .files = &folder};
    if (!posix_clock_init(&clock, &CLOCK, NULL) || !reqtime_init(&memory.times.times, &config)) return false;
    memory.times.running = true;
    memory.times.calls = reqtime_listen(&memory.times.times, TIMEROW_CALL);
    memory.wiring.sockets.system = SYSTEM;
    memory.wiring.sockets.received_kind = RECEIVED;
    memory.sockets.connections[HANDLE].conn = CONN;
    reqtime_accepted(memory.times.calls, HANDLE);
    reqtime_taken(memory.times.calls, HANDLE, core_str_from_cstr("POST /mcp HTTP/1.1\r\n\r\n"));
    return true;
}

static core_str_t name_after(uint32_t missing, uint32_t claimed) {
    static unsigned char payload[ROOM];
    const http_received event = {.conn = CONN, .path_bytes = sizeof PATH - 1u, .body_bytes = claimed};
    const evhost_outlet outlet = {.context = &memory};
    evhost_delivery delivery = {.system = SYSTEM, .payload = payload};
    const timerow *row = &memory.times.times.store.rows[0];
    memcpy(payload, &event, sizeof event);
    memcpy(payload + sizeof event, PATH, sizeof PATH - 1u);
    memcpy(payload + sizeof event + sizeof PATH - 1u, ASKED, sizeof ASKED - 1u);
    delivery.head.kind = RECEIVED;
    delivery.head.len = core_at_most_u32(sizeof event + sizeof PATH + sizeof ASKED - 2u - missing, ROOM);
    if (!call_waiting() || root_times_deliver(&outlet, &delivery)) return (core_str_t){NULL, 0};
    reqtime_closing(memory.times.calls, HANDLE);
    return (core_str_t){row->name, row->name_bytes};
}

static void t_a_call_gets_the_name_of_its_method(ctest_t *test) {
    core_str_t name = name_after(0, sizeof ASKED - 1u);
    CHECK_EQ_MEM(test, name.ptr, name.len, "tools/list", 10);
}

static void t_a_body_that_is_longer_than_the_event_is_not_read(ctest_t *test) {
    core_str_t name = name_after(1, sizeof ASKED - 1u);
    CHECK_EQ_MEM(test, name.ptr, name.len, "other", 5);
    name = name_after(0, sizeof ASKED);
    CHECK_EQ_MEM(test, name.ptr, name.len, "other", 5);
    name = name_after(0, UINT32_MAX);
    CHECK_EQ_MEM(test, name.ptr, name.len, "other", 5);
}

static void t_an_event_shorter_than_its_head_names_nothing(ctest_t *test) {
    core_str_t name = name_after(sizeof(http_received), sizeof ASKED - 1u);
    CHECK_EQ_U64(test, name.len, 0);
}

CTEST_SUITE("roottimes_call",
            {"a_call_gets_the_name_of_its_method", t_a_call_gets_the_name_of_its_method},
            {"a_body_that_is_longer_than_the_event_is_not_read", t_a_body_that_is_longer_than_the_event_is_not_read},
            {"an_event_shorter_than_its_head_names_nothing", t_an_event_shorter_than_its_head_names_nothing})
