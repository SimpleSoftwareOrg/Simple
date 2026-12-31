#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/file/demo_late_so_bytes.h"
#include "apps/demo/file/demo_more_so_bytes.h"
#include "apps/demo/file/demo_wide_so_bytes.h"
#include "apps/demo/host/demo_rooms.h"
#include "apps/demo/host/tests/next_kit.h"
#include "ctest/ctest.h"
#include "lib/drv/rootswap/src/rootswap_internal.h"
#include "lib/io/posix_own/posix_own.h"

enum { LOOK = ROOTLOAD_LOOK_MS, IN_THE_MIDDLE = 4096, INSIDE = 8, REFUSED_FILES = 3, REFUSED_ORDERS = 12, HEAP_BYTES = 64 };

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

__attribute__((noinline)) static bool put_address(void *place, size_t inside) {
    pdl_parts parts;
    uintptr_t address;
    if (!pdl_parts_of(&next_kit.files[0].file, &parts)) return false;
    address = parts.spans[0].start + inside;
    memcpy(place, &address, sizeof address);
    return true;
}

static void check_places(ctest_t *test, const planted *places, size_t count) {
    CHECK(test, exchanged());
    pown_mark();
    for (size_t index = 0; index < count; index++) {
        uintptr_t before = 0;
        memcpy(&before, places[index].place, sizeof before);
        CHECK(test, put_address(places[index].place, INSIDE + sizeof before * index) && !rootload_leave_now(&next_kit));
        CHECK_EQ_U64(test, next_kit.search.where, pown_address(places[index].place));
        CHECK_EQ_STR(test, rootload_name_of(&next_kit, pown_address(places[index].place)), places[index].name);
        memcpy(places[index].place, &before, sizeof before);
    }
    CHECK(test, rootload_leave_now(&next_kit));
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

static const char IN_USE[] = "an application file before is still in use; start the program again";
static const char MAPS_FULL[] = "the list of mapped memory ranges is close to its limit; start the program again";

static bool order_waits_behind_a_file(order_kit_file wanted) {
    const uint64_t kept_ms = ROOTPLAN_KEEP_MS + 4 * LOOK;
    if (!exchanged()) return false;
    pown_mark();
    if (!put_address(&somewhere, INSIDE) || next_kit_look(3 * LOOK) != ROOTSWAP_NOTHING || next_kit.left != ROOTLOAD_STUCK) return false;
    if (next_kit_look(kept_ms) != ROOTSWAP_NOTHING) return false;
    return order_kit_give(wanted) && next_kit_look(kept_ms + LOOK) == ROOTSWAP_NOTHING;
}

static void t_an_order_behind_a_file_in_use_is_taken_by_the_next_start(ctest_t *test) {
    const order_kit_file three = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 3};
    CHECK(test, order_waits_behind_a_file(three));
    CHECK_EQ_I64(test, next_kit_answer()->state, ROOTANSWER_WAITS);
    CHECK_EQ_STR(test, next_kit_answer()->sentence, IN_USE);
    CHECK(test, !next_kit_runs(three) && next_kit_stop(2 * ROOTPLAN_KEEP_MS));
    somewhere = 1;
    CHECK_EQ_STR(test, next_kit_start_again(), "started");
    CHECK(test, next_kit_runs(three) && next_kit_look(0) == ROOTSWAP_NOTHING);
    CHECK_EQ_I64(test, next_kit_answer()->state, ROOTANSWER_SERVING);
}

static void t_a_newer_order_replaces_the_one_that_waits(ctest_t *test) {
    const order_kit_file three = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 3};
    const order_kit_file four = {.bytes = demo_more_so_bytes, .size = demo_more_so_bytes_len, .number = 4};
    CHECK(test, order_waits_behind_a_file(three));
    CHECK(test, order_kit_give(four) && next_kit_look(2 * ROOTPLAN_KEEP_MS) == ROOTSWAP_NOTHING);
    CHECK_EQ_U64(test, next_kit_answer()->number, 4);
    CHECK_EQ_I64(test, next_kit_answer()->state, ROOTANSWER_WAITS);
    CHECK(test, next_kit_stop(3 * ROOTPLAN_KEEP_MS));
    somewhere = 1;
    CHECK_EQ_STR(test, next_kit_start_again(), "started");
    CHECK(test, next_kit_runs(four));
}

static bool is_loaded_and_dropped(order_kit_file wanted) {
    const uint64_t now_ms = wanted.number * 2u * LOOK;
    const rootswap_ended how = {.end = ROOTSWAP_REFUSED, .sentence = "it is refused"};
    if (!order_kit_give(wanted) || next_kit_look(now_ms) != ROOTSWAP_FOUND || !next_kit_settle(now_ms, &how)) return false;
    next_kit_end(how);
    return true;
}

static void t_refused_files_of_any_size_leave_room_for_the_next(ctest_t *test) {
    const order_kit_file one = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    const order_kit_file files[REFUSED_FILES] = {{.bytes = demo_late_so_bytes, .size = demo_late_so_bytes_len},
                                                 {.bytes = demo_more_so_bytes, .size = demo_more_so_bytes_len},
                                                 {.bytes = demo_wide_so_bytes, .size = demo_wide_so_bytes_len}};
    CHECK(test, order_kit_give(one) && strcmp(next_kit_start(), "started") == 0 && next_kit_look(LOOK) == ROOTSWAP_NOTHING);
    pown_mark();
    for (uint32_t index = 0; index < REFUSED_ORDERS; index++) {
        order_kit_file wanted = files[(index + index / REFUSED_FILES) % REFUSED_FILES];
        wanted.number = index + 2u;
        CHECK(test, is_loaded_and_dropped(wanted));
        CHECK_EQ_STR(test, next_kit_answer()->sentence, "it is refused");
    }
}

static void t_an_address_on_the_heap_keeps_the_old_file(ctest_t *test) {
    unsigned char *heap = malloc(HEAP_BYTES);
    CHECK(test, heap != NULL && exchanged());
    pown_mark();
    CHECK(test, heap != NULL && put_address(heap, INSIDE));
    CHECK(test, !rootload_leave_now(&next_kit) || next_kit.search.narrow);
    free(heap);
}

static void t_a_file_that_stays_refuses_the_next_order(ctest_t *test) {
    order_kit_file three = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 3};
    CHECK(test, exchanged());
    pown_mark();
    CHECK(test, put_address(&somewhere, INSIDE));
    CHECK(test, order_kit_give(three) && next_kit_look(3 * LOOK) == ROOTSWAP_NOTHING);
    CHECK_EQ_I64(test, next_kit.left, ROOTLOAD_STUCK);
    CHECK_EQ_I64(test, next_kit_answer()->state, ROOTANSWER_WAITS);
    CHECK_EQ_STR(test, next_kit_answer()->sentence, IN_USE);
    somewhere = 1;
    three.number = 4;
    CHECK(test, order_kit_give(three) && next_kit_look(4 * LOOK) == ROOTSWAP_FOUND);
}

static void t_the_loop_runs_on_while_the_file_is_searched_for(ctest_t *test) {
    uint32_t turns = 1;
    CHECK(test, exchanged());
    pown_mark();
    CHECK(test, next_kit.left == ROOTLOAD_LEAVING);
    CHECK_EQ_I64(test, rootload_leave(&next_kit), ROOTLOAD_SEARCHED);
    while (rootload_leave(&next_kit) == ROOTLOAD_SEARCHED) turns++;
    CHECK_EQ_I64(test, next_kit.left, ROOTLOAD_ALONE);
    CHECK(test, !next_kit.search.marked || turns > 1);
}

static void t_an_address_put_down_during_the_search_is_found(ctest_t *test) {
    CHECK(test, exchanged());
    pown_mark();
    CHECK(test, rootload_leave(&next_kit) == ROOTLOAD_SEARCHED);
    while (next_kit.search.place < UINTPTR_MAX && rootload_leave(&next_kit) == ROOTLOAD_SEARCHED) continue;
    CHECK(test, put_address(&somewhere, INSIDE) && rootload_leave(&next_kit) == ROOTLOAD_STUCK);
    somewhere = 1;
    CHECK(test, rootload_leave_now(&next_kit));
}

static void t_an_order_that_changes_while_it_is_read_is_refused(ctest_t *test) {
    order_kit_file again = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 3};
    rootswap_found found;
    CHECK(test, exchanged());
    pown_mark();
    CHECK(test, put_address(&somewhere, INSIDE) && next_kit_look(3 * LOOK) == ROOTSWAP_NOTHING);
    CHECK_EQ_I64(test, next_kit.left, ROOTLOAD_STUCK);
    somewhere = 1;
    CHECK(test, order_kit_give(again) && next_kit_look_once(4 * LOOK) == ROOTSWAP_GOING);
    CHECK_EQ_I64(test, next_kit.work, ROOTLOAD_LEAVES);
    again.number = 4;
    CHECK(test, order_kit_give(again) && next_kit_look(4 * LOOK) == ROOTSWAP_NOTHING);
    CHECK_EQ_STR(test, next_kit_answer()->sentence, "the order changed while it was read");
    CHECK_EQ_U64(test, next_kit_answer()->number, 3);
    found = next_kit_look(5 * LOOK);
    CHECK_EQ_STR(test, next_kit_answer()->sentence, "");
    CHECK_EQ_I64(test, found, ROOTSWAP_FOUND);
}

static bool grow_maps_near_limit(unsigned char **base, size_t *bytes) {
    enum { PAGE = 4096, MAP_PAGES = 2500 };
    const size_t total = (size_t)MAP_PAGES * PAGE;
    const int zero = open("/dev/zero", O_RDONLY);
    unsigned char *room;
    int closed;
    if (zero < 0) return false;
    room = mmap(NULL, total, PROT_NONE, MAP_PRIVATE, zero, 0);
    closed = close(zero);
    if (room == MAP_FAILED) return false;
    if (closed != 0) {
        munmap(room, total);
        return false;
    }
    *base = room;
    *bytes = total;
    for (size_t page = 0; page < MAP_PAGES; page += 2u) {
        if (mprotect(room + page * PAGE, PAGE, PROT_READ) != 0) return false;
    }
    return true;
}

static void t_a_maps_list_near_its_limit_waits_for_a_start(ctest_t *test) {
    const uint64_t kept_ms = ROOTPLAN_KEEP_MS + 4 * LOOK;
    const order_kit_file three = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 3};
    unsigned char *room = NULL;
    size_t bytes = 0;
    CHECK(test, grow_maps_near_limit(&room, &bytes));
    CHECK(test, exchanged() && next_kit_look(kept_ms) == ROOTSWAP_NOTHING);
    CHECK(test, next_kit.search.maps_bytes >= POWN_MAP_MOST && next_kit.search.maps_full);
    CHECK(test, order_kit_give(three) && next_kit_look(kept_ms + LOOK) == ROOTSWAP_NOTHING);
    CHECK_EQ_I64(test, next_kit_answer()->state, ROOTANSWER_WAITS);
    CHECK_EQ_STR(test, next_kit_answer()->sentence, MAPS_FULL);
    CHECK_EQ_I64(test, munmap(room, bytes), 0);
}

static void t_a_file_in_use_near_the_maps_limit_says_in_use(ctest_t *test) {
    const uint64_t kept_ms = ROOTPLAN_KEEP_MS + 4 * LOOK;
    const order_kit_file three = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 3};
    unsigned char *room = NULL;
    size_t bytes = 0;
    CHECK(test, grow_maps_near_limit(&room, &bytes) && exchanged());
    pown_mark();
    CHECK(test, put_address(&somewhere, INSIDE) && next_kit_look(3 * LOOK) == ROOTSWAP_NOTHING);
    CHECK_EQ_I64(test, next_kit.left, ROOTLOAD_STUCK);
    CHECK(test, next_kit.search.maps_full && next_kit.search.where != 0);
    CHECK(test, next_kit_look(kept_ms) == ROOTSWAP_NOTHING && order_kit_give(three));
    CHECK_EQ_I64(test, next_kit_look(kept_ms + LOOK), ROOTSWAP_NOTHING);
    CHECK_EQ_STR(test, next_kit_answer()->sentence, IN_USE);
    somewhere = 1;
    CHECK_EQ_I64(test, munmap(room, bytes), 0);
}

__attribute__((noinline)) static bool write_min_over_new_pointer(void *place) {
    enum { OVERWRITTEN_BYTES = 4 };
    pdl_parts old_parts;
    pdl_parts new_parts;
    unsigned char bytes[sizeof(uintptr_t)];
    uintptr_t old_addr;
    if (!pdl_parts_of(&next_kit.files[0].file, &old_parts)) return false;
    if (!pdl_parts_of(&next_kit.files[1].file, &new_parts)) return false;
    old_addr = old_parts.spans[0].start + INSIDE;
    memcpy(bytes, &new_parts.spans[0].start, sizeof bytes);
    memcpy(bytes, &old_addr, OVERWRITTEN_BYTES);
    memcpy(place, bytes, sizeof bytes);
    return true;
}

static void t_min_over_new_pointer_closes_old_file_but_real_address_keeps_it(ctest_t *test) {
    unsigned char *slot = (unsigned char *)demo_rooms[1].memory.bytes + IN_THE_MIDDLE;
    uintptr_t before = 0;
    CHECK(test, exchanged());
    pown_mark();
    memcpy(&before, slot, sizeof before);
    CHECK(test, put_address(slot, INSIDE) && !rootload_leave_now(&next_kit));
    CHECK_EQ_U64(test, next_kit.search.where, pown_address(slot));
    CHECK(test, write_min_over_new_pointer(slot));
    CHECK(test, rootload_leave_now(&next_kit));
    CHECK(test, next_kit.files[0].file.handle == NULL && next_kit.left == ROOTLOAD_ALONE);
    memcpy(slot, &before, sizeof before);
}

CTEST_SUITE("leave",
            {"an_address_in_the_room_of_the_new_one_keeps_the_old_file", t_an_address_in_the_room_of_the_new_one_keeps_the_old_file},
            {"an_address_in_the_root_keeps_the_old_file", t_an_address_in_the_root_keeps_the_old_file},
            {"the_loop_runs_on_while_the_file_is_searched_for", t_the_loop_runs_on_while_the_file_is_searched_for},
            {"an_address_put_down_during_the_search_is_found", t_an_address_put_down_during_the_search_is_found},
            {"an_order_that_changes_while_it_is_read_is_refused", t_an_order_that_changes_while_it_is_read_is_refused},
            {"an_order_behind_a_file_in_use_is_taken_by_the_next_start", t_an_order_behind_a_file_in_use_is_taken_by_the_next_start},
            {"a_newer_order_replaces_the_one_that_waits", t_a_newer_order_replaces_the_one_that_waits},
            {"refused_files_of_any_size_leave_room_for_the_next", t_refused_files_of_any_size_leave_room_for_the_next},
            {"an_address_on_the_heap_keeps_the_old_file", t_an_address_on_the_heap_keeps_the_old_file},
            {"a_file_that_stays_refuses_the_next_order", t_a_file_that_stays_refuses_the_next_order},
            {"a_maps_list_near_its_limit_waits_for_a_start", t_a_maps_list_near_its_limit_waits_for_a_start},
            {"a_file_in_use_near_the_maps_limit_says_in_use", t_a_file_in_use_near_the_maps_limit_says_in_use},
            {"min_over_new_pointer_closes_old_file_but_real_address_keeps_it", t_min_over_new_pointer_closes_old_file_but_real_address_keeps_it})
