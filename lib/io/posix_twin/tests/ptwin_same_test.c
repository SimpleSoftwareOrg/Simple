#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_twin/tests/ptwin_kit.h"

enum { PAGES = 4, AREA_PAGES = PAGES * PTWIN_VIEWS, VIEW_BYTES = PAGES * PTWIN_KIT_PAGE, ORDERS = 10000, STEPS = 12, ACTS = 4 };

typedef struct pair {
    ptwin real;
    ptwin copy;
    uint8_t *real_trial;
    uint8_t *copy_trial;
    bool tries;
} pair;

static ptwin_page real_area[AREA_PAGES];
static ptwin_page copy_area[AREA_PAGES];
static uint8_t model[VIEW_BYTES];
static pair both;

static bool same_views(void) {
    if (memcmp(ptwin_true(&both.real), model, VIEW_BYTES) != 0 || memcmp(ptwin_true(&both.copy), model, VIEW_BYTES) != 0) {
        return false;
    }
    if (both.tries) {
        return memcmp(both.real_trial, both.copy_trial, VIEW_BYTES) == 0;
    }
    return true;
}

static bool begin_both(void) {
    both.real_trial = ptwin_begin(&both.real);
    both.copy_trial = ptwin_begin(&both.copy);
    both.tries = both.real_trial != NULL && both.copy_trial != NULL;
    return both.tries && memcmp(both.real_trial, model, VIEW_BYTES) == 0;
}

static bool forget_both(void) {
    both.tries = false;
    return ptwin_forget(&both.real) == PTWIN_OK && ptwin_forget(&both.copy) == PTWIN_OK &&
           memcmp(both.real_trial, model, VIEW_BYTES) == 0 && memcmp(both.copy_trial, model, VIEW_BYTES) == 0;
}

static bool write_both(uint64_t *seed) {
    const ptwin_kit_write what = ptwin_kit_any_write(seed, VIEW_BYTES);
    if (both.tries) {
        ptwin_kit_put(both.real_trial, what);
        ptwin_kit_put(both.copy_trial, what);
        return true;
    }
    ptwin_kit_put(ptwin_true(&both.real), what);
    ptwin_kit_put(ptwin_true(&both.copy), what);
    ptwin_kit_put(model, what);
    return true;
}

static bool step(uint64_t *seed) {
    if (ptwin_kit_random(seed, ACTS) != 0) {
        return write_both(seed);
    }
    return both.tries ? forget_both() : begin_both();
}

static bool one_order(uint64_t *seed) {
    for (uint32_t index = 0; index < STEPS; index++) {
        if (!step(seed) || !same_views()) {
            return false;
        }
    }
    return !both.tries || forget_both();
}

static void t_the_real_and_the_copying_twin_give_the_same_bytes(ctest_t *test) {
    uint64_t seed = 20261224;
    uint32_t good = 0;
    CHECK_EQ_I64(test, ptwin_open_real(&both.real, (ptwin_area){real_area, AREA_PAGES}), PTWIN_OK);
    CHECK_EQ_I64(test, ptwin_open_copy(&both.copy, (ptwin_area){copy_area, AREA_PAGES}), PTWIN_OK);
    for (uint32_t order = 0; order < ORDERS; order++) {
        good += one_order(&seed) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, good, ORDERS);
}

static void t_the_copying_twin_starts_and_ends_with_zeros(ctest_t *test) {
    memset(copy_area, 3, sizeof copy_area);
    CHECK_EQ_I64(test, ptwin_open_copy(&both.copy, (ptwin_area){copy_area, AREA_PAGES}), PTWIN_OK);
    CHECK_EQ_MEM(test, copy_area, VIEW_BYTES, model, VIEW_BYTES);
    CHECK_EQ_MEM(test, copy_area + PAGES, VIEW_BYTES, model, VIEW_BYTES);
    memset(ptwin_begin(&both.copy), 3, VIEW_BYTES);
    memset(ptwin_true(&both.copy), 3, VIEW_BYTES);
    CHECK_EQ_I64(test, ptwin_close(&both.copy), PTWIN_OK);
    CHECK(test, ptwin_true(&both.copy) == NULL && ptwin_begin(&both.copy) == NULL);
    CHECK_EQ_MEM(test, copy_area, VIEW_BYTES, model, VIEW_BYTES);
    CHECK_EQ_MEM(test, copy_area + PAGES, VIEW_BYTES, model, VIEW_BYTES);
}

CTEST_SUITE("posix_twin_same",
            {"the_real_and_the_copying_twin_give_the_same_bytes", t_the_real_and_the_copying_twin_give_the_same_bytes},
            {"the_copying_twin_starts_and_ends_with_zeros", t_the_copying_twin_starts_and_ends_with_zeros})
