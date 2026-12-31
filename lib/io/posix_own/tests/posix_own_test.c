#define _GNU_SOURCE
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_own/posix_own.h"
#include "lib/io/posix_own/tests/stack_kit.h"

enum { PAGE = 4096, PAGES = 64, BYTES = PAGE * PAGES, PLACE = PAGE * 40 + 24, FILE_BYTES = PAGE * 4, MANY_PAGES = POWN_TURN_PAGES * 3 };
enum { HEAD_BYTES = 256, TURNS_MOST = 1000, MIDDLE = PAGE + 8, DEEPER = 448 };
enum { LEFT_BEHIND = 0x5a5a5a5a, ONLY_FOR_THE_CALLS = 1024, SHALLOW_BYTES = 16384 };

static _Alignas(PAGE) unsigned char pages[BYTES];
static _Alignas(PAGE) unsigned char many[MANY_PAGES * PAGE];
static uintptr_t started = 1;
static _Thread_local uintptr_t of_the_thread = 1;
static pown_search search;
static unsigned char *file;

static unsigned char *memory_of(size_t bytes) {
    void *memory = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return memory == MAP_FAILED ? NULL : memory;
}

static bool filled(void) {
    uintptr_t start;
    if (file == NULL) file = memory_of(FILE_BYTES);
    if (file == NULL) return false;
    start = pown_address(file);
    memset(&search, 0, sizeof search);
    search.file = (pown_span){start, start + FILE_BYTES};
    search.parts[0] = (pown_span){start + HEAD_BYTES, start + PAGE};
    search.parts[1] = (pown_span){start + PAGE, start + FILE_BYTES};
    search.part_count = 2;
    return true;
}

static bool begins(void) {
    return pown_open() && filled() && pown_begin(&search) == POWN_GOING;
}

__attribute__((noinline)) static bool begins_deeper(void) {
    static volatile unsigned char seen;
    volatile unsigned char room[DEEPER] = {1};
    pown_mark();
    seen = room[0];
    return seen == 1;
}

static pown_result ends(void) {
    pown_result result = POWN_GOING;
    for (uint32_t turn = 0; turn < TURNS_MOST && result == POWN_GOING; turn++) result = pown_turn(&search);
    return result;
}

static pown_result searched(void) {
    return begins() ? ends() : POWN_FAILED;
}

static bool first_pass_is_over(void) {
    pown_result result = begins() ? POWN_GOING : POWN_FAILED;
    while (result == POWN_GOING && search.place < UINTPTR_MAX) result = pown_turn(&search);
    return result == POWN_GOING;
}

__attribute__((noinline)) static void put(void *place, size_t inside) {
    const unsigned char *address = file + inside;
    memcpy(place, &address, sizeof address);
}

static void t_nothing_is_found_where_nothing_is(ctest_t *test) {
    pown_mark();
    CHECK_EQ_I64(test, searched(), POWN_NOTHING);
    CHECK(test, search.words > search.last_words && search.last_words > 0);
    CHECK_EQ_U64(test, search.where, 0);
    CHECK(test, search.maps_bytes > 0 && search.maps_bytes < POWN_MAP_MOST && !search.maps_full);
}

__attribute__((noinline)) static bool is_found_at(void *place) {
    uintptr_t before;
    bool found;
    memcpy(&before, place, sizeof before);
    put(place, MIDDLE);
    found = searched() == POWN_FOUND && search.where == pown_address(place) && search.found >= search.file.start && search.found < search.file.end;
    memcpy(place, &before, sizeof before);
    return found;
}

static void t_an_address_is_found_in_every_kind_of_memory(ctest_t *test) {
    uintptr_t of_the_stack = 1;
    pown_mark();
    CHECK(test, begins());
    CHECK(test, is_found_at(pages + PLACE) && is_found_at(&started));
    CHECK(test, search.narrow || is_found_at(&of_the_stack));
    CHECK_EQ_I64(test, searched(), POWN_NOTHING);
}

static void t_memory_beside_the_program_is_searched(ctest_t *test) {
    unsigned char *mapped = memory_of(PAGE);
    static char words[] = "one two";
    pown_mark();
    CHECK(test, begins() && mapped != NULL);
    CHECK_EQ_I64(test, searched(), POWN_NOTHING);
    if (search.narrow) return;
    CHECK(test, is_found_at(mapped + HEAD_BYTES) && is_found_at(&of_the_thread));
    memcpy(file + MIDDLE, words, sizeof words);
    CHECK_EQ_STR(test, strtok((char *)file + MIDDLE, " "), "one");
    CHECK_EQ_I64(test, searched(), POWN_FOUND);
    CHECK_EQ_STR(test, strtok(words, " "), "one");
    CHECK(test, munmap(mapped, PAGE) == 0);
}

static void t_only_what_the_file_brought_is_meant(ctest_t *test) {
    pown_mark();
    CHECK(test, begins());
    put(pages + PLACE, 0);
    CHECK_EQ_I64(test, searched(), POWN_NOTHING);
    put(pages + PLACE, HEAD_BYTES - 1u);
    CHECK_EQ_I64(test, searched(), POWN_NOTHING);
    put(pages + PLACE, FILE_BYTES);
    CHECK_EQ_I64(test, searched(), POWN_NOTHING);
    put(pages + PLACE, HEAD_BYTES);
    CHECK_EQ_I64(test, searched(), search.narrow ? POWN_NOTHING : POWN_FOUND);
    put(pages + PLACE, HEAD_BYTES + 1u);
    CHECK_EQ_I64(test, searched(), POWN_FOUND);
    put(pages + PLACE, FILE_BYTES - 1u);
    CHECK_EQ_I64(test, searched(), POWN_FOUND);
    memset(pages + PLACE, 0, sizeof started);
}

static void t_an_address_that_moves_behind_the_search_is_found(ctest_t *test) {
    pown_mark();
    memset(many, 1, sizeof many);
    CHECK(test, first_pass_is_over());
    put(many + PLACE, MIDDLE);
    CHECK_EQ_I64(test, ends(), POWN_FOUND);
    CHECK_EQ_U64(test, search.where, pown_address(many + PLACE));
    memset(many + PLACE, 1, sizeof started);
    CHECK_EQ_I64(test, searched(), POWN_NOTHING);
}

static void t_the_last_turn_reads_only_what_changed(ctest_t *test) {
    pown_mark();
    memset(many, 1, sizeof many);
    CHECK_EQ_I64(test, searched(), POWN_NOTHING);
    CHECK(test, !search.marked || search.last_words * 4u < search.words);
}

static void t_without_marks_the_last_turn_reads_all(ctest_t *test) {
    pown_mark();
    memset(many, 1, sizeof many);
    CHECK(test, begins());
    search.marked = false;
    search.place = UINTPTR_MAX;
    put(many + PLACE, MIDDLE);
    CHECK_EQ_I64(test, pown_turn(&search), POWN_FOUND);
    memset(many + PLACE, 1, sizeof started);
    CHECK_EQ_I64(test, pown_turn(&search), POWN_NOTHING);
    CHECK(test, search.last_words >= sizeof many / sizeof started);
}

static void t_pages_that_nobody_touched_cost_nothing(ctest_t *test) {
    uint64_t before;
    pown_mark();
    memset(many, 1, sizeof many);
    CHECK_EQ_I64(test, searched(), POWN_NOTHING);
    before = search.words;
    CHECK(test, pown_give_back(many, sizeof many));
    CHECK_EQ_I64(test, searched(), POWN_NOTHING);
    CHECK(test, before - search.words > sizeof many / sizeof started * 3u / 4u);
}

static void t_pages_given_back_are_zero(ctest_t *test) {
    memset(pages, 1, sizeof pages);
    CHECK(test, pown_give_back(pages, sizeof pages));
    for (size_t index = 0; index < sizeof pages; index += PAGE / 2u) CHECK_EQ_U64(test, pages[index], 0);
}

static void t_what_is_no_whole_page_is_refused(ctest_t *test) {
    pown_mark();
    CHECK(test, !pown_give_back(pages + 1, PAGE));
    CHECK(test, !pown_give_back(pages, PAGE - 1u));
    CHECK(test, !pown_give_back(NULL, PAGE));
    CHECK(test, pown_open());
    memset(&search, 0, sizeof search);
    CHECK_EQ_I64(test, pown_begin(&search), POWN_FAILED);
}

static void t_a_place_lies_in_a_room_or_beside_it(ctest_t *test) {
    CHECK(test, pown_holds(pages, sizeof pages, pown_address(pages)) && pown_holds(pages, sizeof pages, pown_address(pages + BYTES - 1)));
    CHECK(test, !pown_holds(pages, sizeof pages, pown_address(pages) + BYTES) && !pown_holds(pages, sizeof pages, pown_address(pages) - 1u));
    CHECK(test, !pown_holds(NULL, 0, 0) && !pown_holds(pages, 0, pown_address(pages)));
}

static void t_a_loop_that_did_not_mark_its_place_is_told(ctest_t *test) {
    CHECK(test, begins() && begins_deeper());
    CHECK_EQ_I64(test, ends(), search.narrow ? POWN_NOTHING : POWN_FAILED);
}

static void t_a_program_that_closed_its_memory_goes_on_searching(ctest_t *test) {
    pown_mark();
    CHECK(test, pown_open() && pown_opened());
    CHECK_EQ_I64(test, prctl(PR_SET_DUMPABLE, 0UL, 0UL, 0UL, 0UL), 0);
    for (uint32_t round = 0; round < 2; round++) {
        CHECK(test, begins() && is_found_at(pages + PLACE));
        CHECK_EQ_I64(test, searched(), POWN_NOTHING);
        CHECK(test, search.words > search.last_words);
    }
}

static void t_a_program_that_did_not_open_its_memory_is_told(ctest_t *test) {
    pown_mark();
    CHECK(test, !pown_opened() && filled());
    CHECK_EQ_I64(test, pown_begin(&search), POWN_FAILED);
    CHECK_EQ_I64(test, pown_turn(&search), POWN_FAILED);
}

static void t_nothing_is_left_on_the_stack_after_a_wipe(ctest_t *test) {
    pown_mark();
    CHECK_EQ_I64(test, searched(), POWN_NOTHING);
    stack_kit_paint(LEFT_BEHIND, STACK_KIT_WORDS);
    CHECK(test, stack_kit_left(LEFT_BEHIND) > STACK_KIT_WORDS - ONLY_FOR_THE_CALLS);
    stack_kit_paint(LEFT_BEHIND, STACK_KIT_WORDS);
    CHECK(test, pown_wipe() > 0);
    CHECK(test, stack_kit_left(LEFT_BEHIND) == 0 || search.narrow);
}

static void t_a_wipe_says_how_deep_the_stack_was_used(ctest_t *test) {
    CHECK(test, pown_wipe() > 0);
    CHECK(test, pown_wipe() < SHALLOW_BYTES);
    stack_kit_paint(LEFT_BEHIND, STACK_KIT_WORDS);
    CHECK(test, pown_wipe() <= POWN_STACK_MOST);
    stack_kit_paint(LEFT_BEHIND, STACK_KIT_DEEP_WORDS);
    CHECK(test, pown_wipe() > POWN_STACK_MOST);
    CHECK(test, pown_wipe() < SHALLOW_BYTES);
}

static int32_t in_a_child(void) {
    int32_t state = -1;
    const pid_t child = fork();
    if (child == 0) _exit(pown_opened() || !begins() ? 1 : 0);
    return child > 0 && waitpid(child, &state, 0) == child ? state : -1;
}

static void t_a_child_does_not_search_the_memory_of_its_parent(ctest_t *test) {
    CHECK(test, pown_open());
    CHECK_EQ_I64(test, in_a_child(), 0);
    CHECK(test, pown_opened());
}

static int32_t writable_cap_child(void) {
    enum { MAPS_OVER = 2100 };
    const pid_t child = fork();
    int32_t state = -1;
    if (child == 0) {
        for (uint32_t index = 0; index < MAPS_OVER; index++) {
            const int flags = (index & 1u) != 0 ? MAP_SHARED : MAP_PRIVATE;
            if (mmap(NULL, PAGE, PROT_READ | PROT_WRITE, flags | MAP_ANONYMOUS, -1, 0) == MAP_FAILED) _exit(2);
        }
        pown_mark();
        _exit(searched() == POWN_FAILED && search.maps_full && search.maps_bytes < POWN_MAP_MOST ? 0 : 1);
    }
    return child > 0 && waitpid(child, &state, 0) == child ? state : -1;
}

static void t_too_many_writable_ranges_set_maps_full(ctest_t *test) {
    CHECK_EQ_I64(test, writable_cap_child(), 0);
}

CTEST_SUITE("posix_own",
            {"nothing_is_found_where_nothing_is", t_nothing_is_found_where_nothing_is},
            {"an_address_is_found_in_every_kind_of_memory", t_an_address_is_found_in_every_kind_of_memory},
            {"memory_beside_the_program_is_searched", t_memory_beside_the_program_is_searched},
            {"only_what_the_file_brought_is_meant", t_only_what_the_file_brought_is_meant},
            {"an_address_that_moves_behind_the_search_is_found", t_an_address_that_moves_behind_the_search_is_found},
            {"the_last_turn_reads_only_what_changed", t_the_last_turn_reads_only_what_changed},
            {"without_marks_the_last_turn_reads_all", t_without_marks_the_last_turn_reads_all},
            {"pages_that_nobody_touched_cost_nothing", t_pages_that_nobody_touched_cost_nothing},
            {"pages_given_back_are_zero", t_pages_given_back_are_zero},
            {"a_place_lies_in_a_room_or_beside_it", t_a_place_lies_in_a_room_or_beside_it},
            {"a_loop_that_did_not_mark_its_place_is_told", t_a_loop_that_did_not_mark_its_place_is_told},
            {"a_program_that_closed_its_memory_goes_on_searching", t_a_program_that_closed_its_memory_goes_on_searching},
            {"a_program_that_did_not_open_its_memory_is_told", t_a_program_that_did_not_open_its_memory_is_told},
            {"nothing_is_left_on_the_stack_after_a_wipe", t_nothing_is_left_on_the_stack_after_a_wipe},
            {"a_wipe_says_how_deep_the_stack_was_used", t_a_wipe_says_how_deep_the_stack_was_used},
            {"a_child_does_not_search_the_memory_of_its_parent", t_a_child_does_not_search_the_memory_of_its_parent},
            {"too_many_writable_ranges_set_maps_full", t_too_many_writable_ranges_set_maps_full},
            {"what_is_no_whole_page_is_refused", t_what_is_no_whole_page_is_refused})
