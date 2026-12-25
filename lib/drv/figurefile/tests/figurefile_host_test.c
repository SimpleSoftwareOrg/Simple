#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/figurefile/tests/figurefilehost.h"
#include "lib/drv/figurefile/tests/figurefilekit.h"

static unsigned char with_file[FIGUREFILEHOST_FILE_BYTES];
static unsigned char without_file[FIGUREFILEHOST_FILE_BYTES];

static void t_the_event_file_is_the_same_with_and_without(ctest_t *test) {
    uint64_t with_bytes;
    uint64_t without_bytes = figurefilehost_run(false, without_file);
    CHECK_EQ_U64(test, figurefilekit_last.count, 0);
    with_bytes = figurefilehost_run(true, with_file);
    CHECK_EQ_U64(test, figurefilekit_last.count, 2);
    CHECK(test, without_bytes > 0);
    CHECK_EQ_MEM(test, with_file, with_bytes, without_file, without_bytes);
}

CTEST_SUITE("figurefile_host", {"the_event_file_is_the_same_with_and_without", t_the_event_file_is_the_same_with_and_without})
