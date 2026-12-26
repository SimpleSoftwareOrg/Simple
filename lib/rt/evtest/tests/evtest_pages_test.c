#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/src/evtest_internal.h"
#include "lib/rt/evtest/tests/wide.h"

extern int64_t syscall(int64_t number, ...);

enum {
    MAPPED = WIDE_BYTES + WIDE_PAGE - 40,
    KEPT_AT = 200 * WIDE_PAGE + 7,
    STEPS = 40,
    EARLY_STEPS = 3,
    FILL = 0x33,
    SMALL = 15 * WIDE_PAGE,
    PLAIN = MAP_PRIVATE | 0x20,
    COMMON = MAP_SHARED | 0x20
};

static evtest_kit kit;
static evtest bench;
static unsigned char pattern[WIDE_PAGE];

static uint64_t zeros_in(const unsigned char *bytes, uint32_t count) {
    const evstep_stretch *found = NULL;
    uint64_t sum = 0;
    uint32_t number;
    evtest_pages_begin(&bench);
    number = evtest_zeros(&bench, bytes, count, &found);
    for (uint32_t row = 0; row < number; row++) sum += found[row].bytes;
    evtest_pages_end(&bench);
    return sum;
}

static uint32_t read_all(const unsigned char *bytes) {
    const volatile unsigned char *place = bytes;
    uint32_t sum = 0;
    for (uint32_t index = 0; index < MAPPED; index += WIDE_PAGE) sum += place[index];
    return sum;
}

static unsigned char *map_pages(int32_t kind, int32_t file) {
    unsigned char *place = mmap(NULL, MAPPED, PROT_READ | PROT_WRITE, kind, file, 0);
    return place == MAP_FAILED ? NULL : place;
}

static int32_t filled_file(void) {
    int64_t made = syscall(SYS_memfd_create, "evtest_pages", 0);
    int32_t file = (int32_t)made;
    memset(pattern, FILL, sizeof pattern);
    for (uint32_t page = 0; page < MAPPED / WIDE_PAGE && file >= 0; page++) {
        if (write(file, pattern, sizeof pattern) != WIDE_PAGE) return EVTEST_NO_FILE;
    }
    return file;
}

static bool all_zero_but(const unsigned char *bytes, uint32_t used, unsigned char value) {
    for (uint32_t index = 0; index < WIDE_BYTES; index++) {
        if (bytes[index] != (index == used ? value : 0)) return false;
    }
    return true;
}

static evtest_rc rest(void) {
    wide_order order = {.act = WIDE_REST, .place = WIDE_NEAR, .offset = 0, .value = 0};
    return evtest_wide_step(&kit, &order);
}

static uint32_t failed_steps(uint32_t count) {
    uint32_t failed = 0;
    for (uint32_t step = 0; step < count; step++) {
        if (rest() != EVTEST_OK) failed++;
    }
    return failed;
}

static void t_only_a_page_of_the_kernels_zeros_is_unused(ctest_t *test) {
    bool knows = evtest_wide_knows();
    unsigned char *plain = map_pages(PLAIN, -1);
    CHECK(test, plain != NULL);
    if (plain == NULL) return;
    CHECK_EQ_U64(test, zeros_in(plain, MAPPED), 0);
    CHECK_EQ_U64(test, read_all(plain), 0);
    CHECK_EQ_U64(test, zeros_in(plain, MAPPED), knows ? MAPPED : 0);
    plain[KEPT_AT] = 0;
    CHECK_EQ_U64(test, zeros_in(plain, MAPPED), knows ? MAPPED - WIDE_PAGE : 0);
    CHECK_EQ_U64(test, zeros_in(plain + 1, MAPPED - 2), knows ? MAPPED - 3 * WIDE_PAGE : 0);
    CHECK_EQ_U64(test, zeros_in(plain, SMALL), 0);
    CHECK_EQ_I64(test, munmap(plain, MAPPED), 0);
}

static void t_common_memory_and_files_count_as_used(ctest_t *test) {
    int32_t file = filled_file();
    unsigned char *common = map_pages(COMMON, -1);
    unsigned char *filled = map_pages(MAP_PRIVATE, file);
    CHECK(test, common != NULL && filled != NULL);
    if (common == NULL || filled == NULL) return;
    CHECK_EQ_U64(test, zeros_in(filled, MAPPED), 0);
    CHECK_EQ_U64(test, read_all(common), 0);
    CHECK_EQ_U64(test, zeros_in(common, MAPPED), 0);
    CHECK_EQ_U64(test, read_all(filled), (uint64_t)FILL * (MAPPED / WIDE_PAGE));
    CHECK_EQ_U64(test, zeros_in(filled, MAPPED), 0);
    CHECK_EQ_I64(test, munmap(common, MAPPED), 0);
    CHECK_EQ_I64(test, munmap(filled, MAPPED), 0);
    CHECK_EQ_I64(test, close(file), 0);
}

static void t_pages_written_with_zeros_are_given_back(ctest_t *test) {
    bool knows = evtest_wide_knows();
    unsigned char *near = evtest_wide_states[WIDE_NEAR].bytes;
    const evstep_stretch *found = NULL;
    memset(pattern, FILL, sizeof pattern);
    memcpy(near, pattern, sizeof pattern);
    for (uint32_t page = 1; page < WIDE_PAGES; page++) memcpy(near + page * WIDE_PAGE, pattern, sizeof pattern);
    CHECK(test, evtest_wide_open(&kit));
    near[KEPT_AT] = FILL;
    CHECK_EQ_U64(test, failed_steps(EARLY_STEPS), 0);
    CHECK(test, !evtest_wide_unused(near + 2 * WIDE_PAGE));
    CHECK_EQ_U64(test, failed_steps(1), 0);
    CHECK_EQ_U64(test, evtest_wide_unused(near + 2 * WIDE_PAGE), knows);
    CHECK(test, !evtest_wide_unused(near + KEPT_AT));
    CHECK(test, all_zero_but(near, KEPT_AT, FILL));
    evtest_pages_begin(&kit.bench);
    CHECK_EQ_U64(test, evtest_zeros(&kit.bench, near, WIDE_BYTES, &found), knows ? 2 : 0);
    evtest_pages_end(&kit.bench);
}

static void t_a_bench_that_clears_again_is_left_alone_for_longer(ctest_t *test) {
    uint64_t whole = evtest_wide_knows() ? (WIDE_PAGES - 3) * WIDE_PAGE : 0;
    wide_state *near = &evtest_wide_states[WIDE_NEAR];
    CHECK(test, evtest_wide_open(&kit));
    near->bytes[KEPT_AT] = FILL;
    memset(near->bytes, 0, sizeof near->bytes);
    CHECK_EQ_U64(test, failed_steps(4), 0);
    CHECK(test, kit.bench.pages.given >= whole);
    memset(near->bytes, 0, sizeof near->bytes);
    CHECK_EQ_U64(test, failed_steps(4), 0);
    CHECK_EQ_U64(test, kit.bench.pages.given, 0);
    CHECK(test, !evtest_wide_unused(near->bytes + 2 * WIDE_PAGE));
    CHECK_EQ_U64(test, kit.bench.pages.due, whole == 0 ? 16 : 32);
    CHECK_EQ_U64(test, failed_steps(24), 0);
    CHECK_EQ_U64(test, evtest_wide_unused(near->bytes + 2 * WIDE_PAGE), whole > 0);
}

static void t_asking_rests_while_it_finds_little(ctest_t *test) {
    bool knows = evtest_wide_knows();
    CHECK(test, evtest_wide_open(&kit));
    CHECK_EQ_U64(test, failed_steps(4), 0);
    for (uint32_t place = WIDE_OWN; place <= WIDE_NEAR; place++) {
        for (uint32_t page = 0; page < WIDE_PAGES; page++) evtest_wide_states[place].bytes[page * WIDE_PAGE + 80] = 1;
    }
    CHECK_EQ_U64(test, failed_steps(1), 0);
    CHECK(test, !knows || kit.bench.pages.rest == 8);
    memset(kit.bench.pages.runs, 0, sizeof kit.bench.pages.runs);
    CHECK_EQ_U64(test, failed_steps(2), 0);
    CHECK_EQ_U64(test, kit.bench.pages.runs[0].marks, 0);
    CHECK_EQ_U64(test, kit.bench.pages.asked, 0);
    CHECK_EQ_U64(test, failed_steps(6), 0);
    CHECK(test, !knows || (kit.bench.pages.asked > 0 && kit.bench.pages.found == 0));
}

static void t_a_few_pages_in_use_again_are_given_back_at_the_next_look(ctest_t *test) {
    bool knows = evtest_wide_knows();
    wide_state *near = &evtest_wide_states[WIDE_NEAR];
    CHECK(test, evtest_wide_open(&kit));
    memset(near->bytes, 0, sizeof near->bytes);
    CHECK_EQ_U64(test, failed_steps(4), 0);
    memset(near->bytes, 0, 9 * WIDE_PAGE);
    CHECK_EQ_U64(test, failed_steps(4), 0);
    CHECK_EQ_U64(test, evtest_wide_unused(near->bytes + 2 * WIDE_PAGE), knows);
    CHECK_EQ_U64(test, kit.bench.pages.due, 16);
}

static void t_after_giving_back_it_asks_at_once(ctest_t *test) {
    bool knows = evtest_wide_knows();
    CHECK(test, evtest_wide_open(&kit));
    memset(evtest_wide_states, FILL, sizeof evtest_wide_states);
    CHECK_EQ_U64(test, failed_steps(4), 0);
    CHECK(test, !knows || kit.bench.pages.rest == 8);
    memset(evtest_wide_states, 0, sizeof evtest_wide_states);
    CHECK_EQ_U64(test, failed_steps(4), 0);
    CHECK_EQ_U64(test, kit.bench.pages.found > 0, knows);
}

static void given_back_on(ctest_t *test, unsigned char *near) {
    CHECK(test, near != NULL);
    if (near == NULL) return;
    memset(near, 0, MAPPED);
    near[KEPT_AT] = FILL;
    CHECK(test, evtest_wide_open_on(&kit, near));
    near[KEPT_AT] = FILL;
    CHECK_EQ_U64(test, failed_steps(STEPS), 0);
    CHECK(test, all_zero_but(near, KEPT_AT, FILL));
    CHECK_EQ_I64(test, munmap(near, MAPPED), 0);
}

static void t_a_state_on_a_file_or_common_memory_keeps_its_bytes(ctest_t *test) {
    int32_t file = filled_file();
    CHECK(test, file >= 0);
    given_back_on(test, map_pages(MAP_PRIVATE, file));
    given_back_on(test, map_pages(MAP_SHARED, file));
    given_back_on(test, map_pages(COMMON, -1));
    given_back_on(test, map_pages(PLAIN, -1));
    CHECK_EQ_I64(test, close(file), 0);
}

static void t_a_step_and_a_delivery_ask_for_the_zeros(ctest_t *test) {
    uint64_t wanted = evtest_wide_knows() ? EVTEST_ZERO_MARK : 0;
    wide_order order = {.act = WIDE_REST, .place = WIDE_NEAR, .offset = 0, .value = 0};
    CHECK(test, evtest_wide_open(&kit));
    CHECK_EQ_I64(test, rest(), EVTEST_OK);
    CHECK_EQ_U64(test, kit.bench.pages.runs[0].marks, wanted);
    memset(&kit.bench.pages, 0, sizeof kit.bench.pages);
    CHECK_EQ_I64(test, evtest_wide_deliver(&kit, &order), EVTEST_OK);
    CHECK_EQ_U64(test, kit.bench.pages.runs[0].marks, wanted);
}

static void t_no_file_stays_open_after_a_step(ctest_t *test) {
    int32_t before = open("/dev/null", O_RDONLY);
    int32_t after;
    CHECK(test, before >= 0);
    CHECK_EQ_I64(test, close(before), 0);
    CHECK(test, evtest_wide_open(&kit));
    CHECK_EQ_U64(test, failed_steps(STEPS), 0);
    after = open("/dev/null", O_RDONLY);
    CHECK_EQ_I64(test, after, before);
    CHECK_EQ_I64(test, close(after), 0);
}

CTEST_SUITE("evtest_pages",
            {"only_a_page_of_the_kernels_zeros_is_unused", t_only_a_page_of_the_kernels_zeros_is_unused},
            {"common_memory_and_files_count_as_used", t_common_memory_and_files_count_as_used},
            {"pages_written_with_zeros_are_given_back", t_pages_written_with_zeros_are_given_back},
            {"a_bench_that_clears_again_is_left_alone_for_longer",
             t_a_bench_that_clears_again_is_left_alone_for_longer},
            {"a_few_pages_in_use_again_are_given_back_at_the_next_look",
             t_a_few_pages_in_use_again_are_given_back_at_the_next_look},
            {"after_giving_back_it_asks_at_once", t_after_giving_back_it_asks_at_once},
            {"asking_rests_while_it_finds_little", t_asking_rests_while_it_finds_little},
            {"a_state_on_a_file_or_common_memory_keeps_its_bytes", t_a_state_on_a_file_or_common_memory_keeps_its_bytes},
            {"a_step_and_a_delivery_ask_for_the_zeros", t_a_step_and_a_delivery_ask_for_the_zeros},
            {"no_file_stays_open_after_a_step", t_no_file_stays_open_after_a_step})
