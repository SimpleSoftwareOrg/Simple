#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_own/src/own_internal.h"

static pown_maps maps;

static bool reads(const char *text) {
    return pown_maps_read(&maps, text, strlen(text));
}

static bool is_map(uint32_t index, uintptr_t start, uintptr_t end, bool named) {
    return maps.spans[index].start == start && maps.spans[index].end == end && maps.named[index] == named;
}

static void t_only_what_can_be_written_is_kept(ctest_t *test) {
    CHECK(test, reads("1000-2000 r--p 00000000 00:2c 14 /bin/one\n"
                      "2000-3000 rw-p 00001000 00:2c 14 /bin/one\n"
                      "3000-9000 rw-p 00000000 00:00 0 \n"
                      "a000-b000 rw-p 00000000 00:00 0 \n"
                      "c000-d000 r-xp 00000000 00:00 0 [vdso]\n"
                      "ffff1000-ffff3000 rw-p 00000000 00:00 0 [stack]\n"));
    CHECK_EQ_U64(test, maps.count, 4);
    CHECK(test, is_map(0, 0x2000, 0x3000, true) && is_map(1, 0x3000, 0x9000, true));
    CHECK(test, is_map(2, 0xa000, 0xb000, false) && is_map(3, 0xffff1000, 0xffff3000, true));
    CHECK(test, !maps.shadowed && maps.stack == 3);
}

static void t_a_name_given_to_plain_memory_is_no_name(ctest_t *test) {
    CHECK(test, reads("a000-b000 rw-p 00000000 00:00 0 [anon:room]\nc000-d000 rw-p 00000000 00:00 0 [heap]\n"));
    CHECK(test, is_map(0, 0xa000, 0xb000, false) && is_map(1, 0xc000, 0xd000, true));
}

static void t_only_the_room_behind_the_program_belongs_to_a_name(ctest_t *test) {
    CHECK(test, reads("2000-3000 rw-p 00001000 00:2c 14 /bin/one\n"
                      "3000-9000 rw-p 00000000 00:00 0 \n"
                      "a000-b000 rw-s 00000000 00:01 15 /dev/zero (deleted)\n"
                      "b000-c000 rw-p 00000000 00:00 0 \n"
                      "d000-e000 rw-p 00001000 00:2c 16 /lib/two\n"
                      "e000-f000 rw-p 00000000 00:00 0 \n"));
    CHECK(test, is_map(1, 0x3000, 0x9000, true) && is_map(2, 0xa000, 0xb000, true) && is_map(3, 0xb000, 0xc000, false));
    CHECK(test, is_map(4, 0xd000, 0xe000, true) && is_map(5, 0xe000, 0xf000, false));
}

static void t_a_shadow_is_seen(ctest_t *test) {
    CHECK(test, reads("02008fff7000-10007fff8000 rw-p 00000000 00:00 0 \n") && maps.shadowed);
    CHECK(test, reads("1000-2000 rw-p 00000000 00:00 0 \n") && !maps.shadowed);
}

static void t_what_is_no_list_is_refused(ctest_t *test) {
    CHECK(test, !reads("") && !reads("1000-2000 rw-p 00000000 00:00 0 "));
    CHECK(test, !reads("1000 2000 rw-p\n") && !reads("2000-1000 rw-p\n") && !reads("1000-2000 rw\n") && !reads("\n"));
}

CTEST_SUITE("maps", {"only_what_can_be_written_is_kept", t_only_what_can_be_written_is_kept},
            {"a_name_given_to_plain_memory_is_no_name", t_a_name_given_to_plain_memory_is_no_name}, {"a_shadow_is_seen", t_a_shadow_is_seen},
            {"only_the_room_behind_the_program_belongs_to_a_name", t_only_the_room_behind_the_program_belongs_to_a_name},
            {"what_is_no_list_is_refused", t_what_is_no_list_is_refused})
