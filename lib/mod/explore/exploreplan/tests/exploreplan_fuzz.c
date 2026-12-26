#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/explore/exploreplan/tests/exploreplan_kit.h"

static exploreplan_test_run fuzz_run;
static exploreplan_book fuzz_saved;

static void rest_fuzz(const uint8_t *data) {
    exploreplan_test_rested_args rest = {.version = (uint64_t)((data[1] % 16) + 1), .target = (uint32_t)((data[2] % 8) + 1),
                                         .until_us = (fuzz_run.now_s + data[3]) * EXPLOREPLAN_MICROS_PER_S};
    (void)exploreplan_test_rested(&fuzz_run, &rest);
}

static void step_fuzz(const uint8_t *data) {
    char name[16];
    uint8_t op_code = (uint8_t)(data[0] % 7);
    if (op_code == 0 || op_code == 1) {
        exploreplan_test_format_name(name, data[1] % 12);
        exploreplan_test_told_args args = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                           .what = (uint8_t)((data[2] % 5) + 1),
                                           .has_screen = (uint8_t)(data[3] % 3),
                                           .source_system = EXPLORE_SOURCE_LANDING,
                                           .app_mark = (uint8_t)((data[4] % 12) + 1), .name = name};
        (void)exploreplan_test_told(&fuzz_run, &args);
    } else if (op_code == 2) {
        uint32_t pieces = (uint32_t)(data[3] % 10);
        uint32_t fresh = data[4] & 1u;
        exploreplan_test_tally_args tal = {.version = (uint64_t)((data[1] % 8) + 1),
                                           .target = (uint32_t)((data[2] % 8) + 1),
                                           .pieces = pieces, .fresh = fresh,
                                           .dull_pieces = fresh != 0 ? (pieces > 0 ? pieces - 1 : 0) : pieces};
        (void)exploreplan_test_tally(&fuzz_run, &tal);
    } else if (op_code == 3) {
        (void)exploreplan_test_screens(&fuzz_run, (uint8_t)((data[1] % 5) + 1));
    } else if (op_code == 4) {
        (void)exploreplan_test_switch(&fuzz_run, (uint32_t)((data[1] % 6) + 1),
                                      (uint8_t)(data[2] & 1u), (uint8_t)((data[3] % 2) + 1));
    } else if (op_code == 5) {
        rest_fuzz(data);
    } else {
        (void)exploreplan_test_tick(&fuzz_run, fuzz_run.now_s + (int64_t)(data[1] % 20) * 100);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t pos = 0;
    (void)exploreplan_test_open(&fuzz_run);
    (void)exploreplan_test_start(&fuzz_run, 1, 1798100000);
    (void)exploreplan_test_screens(&fuzz_run, 1);
    while (pos + 5 <= size && pos < 160) {
        step_fuzz(data + pos);
        pos += 5;
    }
    const exploreplan_book *book = exploreplan_test_book(&fuzz_run);
    if (exploreplan_row_count(book) > EXPLOREPLAN_MAX_ROWS) __builtin_trap();
    if (exploreplan_target_count(book) > EXPLOREPLAN_MAX_TARGETS) __builtin_trap();
    memcpy(&fuzz_saved, book, sizeof fuzz_saved);
    if (evtest_kit_refold(&fuzz_run.kit) != EVTEST_OK) __builtin_trap();
    if (memcmp(exploreplan_test_book(&fuzz_run), &fuzz_saved, sizeof fuzz_saved) != 0) __builtin_trap();
    return 0;
}
