#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>

#include "ctest/ctest.h"
#include "lib/rt/evgraft/evgraft.h"
#include "lib/rt/evgraft/tests/evgraft_demo_app.h"
#include "lib/rt/evgraft/tests/evgraft_demo_twin.h"
#include "lib/rt/evgraft/tests/evgraft_kit.h"

enum { PAGE_BYTES = 4096, WIDE_BYTES = 3 * PAGE_BYTES + 20, ROOM_BYTES = 8 * PAGE_BYTES };

static evgraft_twin_grown twin;
static ev_system grafted;
static _Alignas(8) unsigned char tables[EVGRAFT_KIT_TABLE_CAP];
static _Alignas(8) unsigned char dirty[ROOM_BYTES];
static _Alignas(PAGE_BYTES) unsigned char pages[ROOM_BYTES];

static size_t wide_twin(void) {
    evgraft_need_args args = {.foreign = &twin.base.kiosk, .apps = evgraft_app_systems, .app_count = 2};
    evgraft_need_bytes need;
    evgraft_twin_copy(&twin.base);
    twin.base.book_module.state_bytes = WIDE_BYTES;
    twin.base.kiosk_shared[0].state_bytes = WIDE_BYTES;
    if (evgraft_need(&args, &need, NULL) != EVGRAFT_OK || need.state_bytes > ROOM_BYTES) return 0;
    return need.state_bytes;
}

static bool graft_into(unsigned char *states) {
    evgraft_args args = {.foreign = &twin.base.kiosk, .apps = evgraft_app_systems, .app_count = 2,
                         .table_mem = tables, .table_bytes = sizeof tables, .state_mem = states, .state_bytes = ROOM_BYTES};
    return evgraft_graft(&grafted, &args, NULL) == EVGRAFT_OK;
}

static bool may_be(int access) {
    return mprotect(pages, sizeof pages, access) == 0;
}

static void t_states_are_the_same_in_fresh_and_in_used_memory(ctest_t *test) {
    size_t bytes = wide_twin();
    memset(pages, 0, sizeof pages);
    CHECK(test, bytes > WIDE_BYTES && graft_into(pages));
    memset(dirty, EVGRAFT_KIT_SENTINEL, sizeof dirty);
    CHECK(test, graft_into(dirty) && memcmp(dirty, pages, bytes) == 0);
    CHECK_EQ_U64(test, dirty[bytes], EVGRAFT_KIT_SENTINEL);
}

static void t_one_wrong_byte_anywhere_is_put_right(ctest_t *test) {
    static unsigned char clean[ROOM_BYTES];
    size_t bytes = wide_twin();
    uint32_t wrong = 0;
    CHECK(test, bytes > 0 && graft_into(clean));
    memcpy(dirty, clean, sizeof dirty);
    for (size_t place = 0; place < bytes; place++) {
        dirty[place] ^= EVGRAFT_KIT_SENTINEL;
        if (!graft_into(dirty) || memcmp(dirty, clean, bytes) != 0) wrong++;
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void t_memory_that_is_right_already_is_not_written(ctest_t *test) {
    CHECK(test, wide_twin() > 0 && graft_into(pages));
    CHECK(test, may_be(PROT_READ) && graft_into(pages));
    CHECK(test, may_be(PROT_READ | PROT_WRITE));
}

static void t_a_state_that_begins_as_zeroes_leaves_fresh_pages_alone(ctest_t *test) {
    CHECK(test, wide_twin() > 0);
    memset(pages, 0, sizeof pages);
    twin.base.kiosk_instances[1].initial = NULL;
    CHECK(test, may_be(PROT_READ) && graft_into(pages));
    CHECK(test, may_be(PROT_READ | PROT_WRITE));
}

CTEST_SUITE("evgraft_states", {"states_are_the_same_in_fresh_and_in_used_memory", t_states_are_the_same_in_fresh_and_in_used_memory},
            {"one_wrong_byte_anywhere_is_put_right", t_one_wrong_byte_anywhere_is_put_right},
            {"memory_that_is_right_already_is_not_written", t_memory_that_is_right_already_is_not_written},
            {"a_state_that_begins_as_zeroes_leaves_fresh_pages_alone", t_a_state_that_begins_as_zeroes_leaves_fresh_pages_alone})
