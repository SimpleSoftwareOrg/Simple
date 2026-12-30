#include <string.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/host/demo_rooms.h"
#include "apps/demo/host/tests/next_kit.h"
#include "ctest/ctest.h"
#include "lib/drv/rootswap/src/rootswap_internal.h"
#include "lib/io/posix_own/posix_own.h"

enum { LOOK = ROOTLOAD_LOOK_MS, IN_THE_MIDDLE = 4096 };

typedef struct planted {
    void *place;
    const char *name;
} planted;

static uintptr_t somewhere = 1;

static bool exchanged(void) {
    order_kit_file one = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    order_kit_file two = {.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 2};
    if (!order_kit_give(one) || strcmp(next_kit_start(), "started") != 0 || next_kit_look(LOOK) != ROOTSWAP_NOTHING) return false;
    return order_kit_give(two) && next_kit_switch(2 * LOOK);
}

static void check_places(ctest_t *test, const planted *places, size_t count) {
    pdl_span span;
    CHECK(test, exchanged() && pdl_range(&next_kit.files[0].file, &span));
    for (size_t index = 0; index < count; index++) {
        uintptr_t before = 0;
        const uintptr_t address = span.start + 8u * index;
        memcpy(&before, places[index].place, sizeof before);
        memcpy(places[index].place, &address, sizeof address);
        CHECK(test, !rootload_leave(&next_kit));
        CHECK_EQ_STR(test, rootload_name_of(&next_kit, pown_address(places[index].place)), places[index].name);
        memcpy(places[index].place, &before, sizeof before);
    }
    CHECK(test, rootload_leave(&next_kit));
    CHECK(test, next_kit.files[0].file.handle == NULL && next_kit.left == ROOTLOAD_ALONE);
}

static void t_an_address_in_the_room_of_the_new_one_keeps_the_old_file(ctest_t *test) {
    const evseat_room *room = &demo_rooms[1];
    const planted places[] = {{(unsigned char *)room->states + IN_THE_MIDDLE, "the states"},
                              {(unsigned char *)room->tables + IN_THE_MIDDLE, "the tables"},
                              {(unsigned char *)room->memory.bytes + IN_THE_MIDDLE, "the memory of the event host"},
                              {(unsigned char *)room->scratch + IN_THE_MIDDLE, "the scratch memory"},
                              {&room->plan.kinds[1], "the plan"},
                              {&room->plan.refs[1], "the plan"},
                              {&room->plan.instances[1], "the plan"},
                              {&next_kit.seats[1].config.bindings, "the loader"},
                              {&somewhere, "memory without a name"}};
    check_places(test, places, sizeof places / sizeof places[0]);
}

static void t_an_address_in_the_root_keeps_the_old_file(ctest_t *test) {
    root_memory *memory = &rootswap_memories[1];
    const planted places[] = {{&rootswap_one.other.config, "the exchange"},
                              {&memory->store, "the secrets"},
                              {&memory->host.config.application, "the event host"},
                              {&memory->loop, "the loop"},
                              {&memory->sockets.config, "the socket driver"},
                              {&memory->calls, "the driver of outside calls"},
                              {&memory->stores, "the blob driver"},
                              {&memory->media.page, "the media driver"},
                              {&memory->hooks, "the hooks driver"},
                              {&memory->keys, "the key page driver"},
                              {&memory->pages, "the pages driver"},
                              {&memory->times, "the request times"},
                              {&memory->access.kept, "the access table"},
                              {&memory->wiring, "the wiring"},
                              {&memory->hosting.application, "the settings of the event host"},
                              {&memory->settings, "the root"}};
    check_places(test, places, sizeof places / sizeof places[0]);
}

static void t_a_file_that_stays_refuses_the_next_order(ctest_t *test) {
    order_kit_file three = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 3};
    pdl_span span;
    CHECK(test, exchanged() && pdl_range(&next_kit.files[0].file, &span));
    somewhere = span.end - 1u;
    CHECK(test, order_kit_give(three) && next_kit_look(3 * LOOK) == ROOTSWAP_NOTHING);
    CHECK_EQ_I64(test, next_kit.left, ROOTLOAD_STUCK);
    CHECK_EQ_STR(test, next_kit_answer()->sentence, "an application file before is still in use; start the program again");
    somewhere = 1;
    three.number = 4;
    CHECK(test, order_kit_give(three) && next_kit_look(4 * LOOK) == ROOTSWAP_FOUND);
}

CTEST_SUITE("leave",
            {"an_address_in_the_room_of_the_new_one_keeps_the_old_file", t_an_address_in_the_room_of_the_new_one_keeps_the_old_file},
            {"an_address_in_the_root_keeps_the_old_file", t_an_address_in_the_root_keeps_the_old_file},
            {"a_file_that_stays_refuses_the_next_order", t_a_file_that_stays_refuses_the_next_order})
