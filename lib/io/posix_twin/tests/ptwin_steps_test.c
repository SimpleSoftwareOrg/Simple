#include <errno.h>
#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_twin/tests/ptwin_kit.h"

enum { FILE_NUMBER = 0, PAGES = 3, AREA_PAGES = PAGES * PTWIN_VIEWS, LOG_BYTES = 16, NEVER = 0 };

typedef struct fake_world {
    int64_t page;
    uint32_t fails_at;
    uint32_t calls;
    uint32_t wrong;
    char log[LOG_BYTES];
} fake_world;

static ptwin_page area[AREA_PAGES + 1];
static const ptwin_area whole = {area, AREA_PAGES};
static fake_world world;
static ptwin twin;

static int64_t note(fake_world *self, char letter, bool right) {
    self->wrong += right ? 0u : 1u;
    if (self->calls + 1u < LOG_BYTES) {
        self->log[self->calls] = letter;
    }
    self->calls++;
    return self->calls == self->fails_at ? -(int64_t)EAGAIN : 0;
}

static int64_t fake_page(void *context) {
    const fake_world *self = context;
    return self->page;
}

static int64_t fake_create(void *context) {
    const int64_t said = note(context, 'n', true);
    return said < 0 ? said : FILE_NUMBER;
}

static int64_t fake_resize(void *context, int32_t file, size_t bytes) {
    return note(context, 'r', file == FILE_NUMBER && bytes == sizeof area[0] * PAGES);
}

static int64_t fake_map(void *context, ptwin_area place, int32_t file, ptwin_kind kind) {
    if (kind == PTWIN_KIND_PLAIN) {
        return note(context, 'p', place.pages == area && place.count == AREA_PAGES && file == -1);
    }
    if (kind == PTWIN_KIND_TRUE) {
        return note(context, 's', place.pages == area && place.count == PAGES && file == FILE_NUMBER);
    }
    return note(context, 't', place.pages == area + PAGES && place.count == PAGES && file == FILE_NUMBER);
}

static int64_t fake_drop(void *context, ptwin_area place) {
    return note(context, 'd', place.pages == area + PAGES && place.count == PAGES);
}

static void fake_close(void *context, int32_t file) {
    (void)note(context, 'c', file == FILE_NUMBER);
}

static const ptwin_sys fake_sys = {.page_bytes = fake_page,
                                   .create = fake_create,
                                   .resize = fake_resize,
                                   .map = fake_map,
                                   .drop = fake_drop,
                                   .close = fake_close};

static ptwin_rc open_fake(uint32_t fails_at) {
    world = (fake_world){.page = PTWIN_KIT_PAGE, .fails_at = fails_at};
    return ptwin_open(&twin, &fake_sys, &world, whole);
}

static void check_calls(ctest_t *test, const char *calls) {
    CHECK_EQ_STR(test, world.log, calls);
    CHECK_EQ_U64(test, world.wrong, 0);
}

static void t_each_failed_call_of_open_is_an_error(ctest_t *test) {
    static const char *const logs[] = {"n", "nrc", "nrspc", "nrstpc"};
    for (uint32_t index = 0; index < sizeof logs / sizeof logs[0]; index++) {
        CHECK_EQ_I64(test, open_fake(index + 1u), PTWIN_E_SYSTEM);
        check_calls(test, logs[index]);
        CHECK(test, ptwin_true(&twin) == NULL && ptwin_begin(&twin) == NULL);
        CHECK_EQ_I64(test, ptwin_forget(&twin), PTWIN_E_CLOSED);
        CHECK_EQ_I64(test, ptwin_close(&twin), PTWIN_E_CLOSED);
        check_calls(test, logs[index]);
    }
    CHECK_EQ_I64(test, open_fake(NEVER), PTWIN_OK);
    check_calls(test, "nrstc");
}

static void t_after_a_failed_forget_there_is_no_trial(ctest_t *test) {
    CHECK_EQ_I64(test, open_fake(6), PTWIN_OK);
    CHECK(test, ptwin_begin(&twin) == area + PAGES);
    CHECK_EQ_I64(test, ptwin_forget(&twin), PTWIN_E_SYSTEM);
    CHECK(test, ptwin_begin(&twin) == NULL);
    CHECK(test, ptwin_true(&twin) == area);
    CHECK_EQ_I64(test, ptwin_forget(&twin), PTWIN_OK);
    CHECK(test, ptwin_begin(&twin) == area + PAGES);
    check_calls(test, "nrstcdd");
}

static void t_no_second_trial_without_forget(ctest_t *test) {
    CHECK_EQ_I64(test, open_fake(NEVER), PTWIN_OK);
    CHECK(test, ptwin_begin(&twin) != NULL);
    CHECK(test, ptwin_begin(&twin) == NULL);
    CHECK_EQ_I64(test, ptwin_forget(&twin), PTWIN_OK);
    CHECK_EQ_I64(test, ptwin_forget(&twin), PTWIN_OK);
    CHECK(test, ptwin_begin(&twin) != NULL);
    check_calls(test, "nrstcdd");
}

static void t_a_failed_close_is_an_error(ctest_t *test) {
    CHECK_EQ_I64(test, open_fake(6), PTWIN_OK);
    CHECK_EQ_I64(test, ptwin_close(&twin), PTWIN_E_SYSTEM);
    check_calls(test, "nrstcp");
    CHECK(test, ptwin_true(&twin) == NULL);
    CHECK_EQ_I64(test, ptwin_close(&twin), PTWIN_E_CLOSED);
}

static void t_an_area_without_two_equal_halves_is_refused(ctest_t *test) {
    const ptwin_area cases[] = {{NULL, AREA_PAGES}, {area, 0}, {area, 1}, {area, AREA_PAGES + 1}};
    memset(area, 6, sizeof area);
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        world = (fake_world){.page = PTWIN_KIT_PAGE};
        CHECK_EQ_I64(test, ptwin_open(&twin, &fake_sys, &world, cases[index]), PTWIN_E_ARG);
        CHECK(test, ptwin_true(&twin) == NULL);
        CHECK_EQ_I64(test, ptwin_open_copy(&twin, cases[index]), PTWIN_E_ARG);
        CHECK(test, ptwin_true(&twin) == NULL);
        check_calls(test, "");
    }
    CHECK(test, area[0].bytes[0] == 6 && memcmp(area, area[0].bytes + 1, sizeof area - 1u) == 0);
}

static void t_a_system_with_other_pages_is_refused(ctest_t *test) {
    static const int64_t others[] = {-1, 0, PTWIN_KIT_PAGE / 2, PTWIN_KIT_PAGE * 2};
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        world = (fake_world){.page = others[index]};
        CHECK_EQ_I64(test, ptwin_open(&twin, &fake_sys, &world, whole), PTWIN_E_SYSTEM);
        CHECK(test, ptwin_true(&twin) == NULL);
        check_calls(test, "");
    }
}

static void t_a_table_with_a_hole_is_refused(ctest_t *test) {
    static ptwin_sys holed[6];
    for (size_t index = 0; index < sizeof holed / sizeof holed[0]; index++) holed[index] = fake_sys;
    holed[0].page_bytes = NULL;
    holed[1].create = NULL;
    holed[2].resize = NULL;
    holed[3].map = NULL;
    holed[4].drop = NULL;
    holed[5].close = NULL;
    for (size_t index = 0; index < sizeof holed / sizeof holed[0]; index++) {
        CHECK_EQ_I64(test, ptwin_open(&twin, &holed[index], &world, whole), PTWIN_E_ARG);
    }
    CHECK_EQ_I64(test, ptwin_open(&twin, NULL, &world, whole), PTWIN_E_ARG);
    CHECK_EQ_I64(test, ptwin_open(NULL, &fake_sys, &world, whole), PTWIN_E_ARG);
    CHECK_EQ_I64(test, ptwin_open_copy(NULL, whole), PTWIN_E_ARG);
    CHECK(test, ptwin_true(NULL) == NULL && ptwin_begin(NULL) == NULL);
    CHECK(test, ptwin_forget(NULL) == PTWIN_E_CLOSED && ptwin_close(NULL) == PTWIN_E_CLOSED);
}

static int64_t fail_trial_and_plain(void *context, ptwin_area place, int32_t file, ptwin_kind kind) {
    if (kind == PTWIN_KIND_TRUE) {
        return note(context, 's', place.pages == area && place.count == PAGES && file == FILE_NUMBER);
    }
    (void)note(context, kind == PTWIN_KIND_PLAIN ? 'p' : 't', true);
    return -(int64_t)EAGAIN;
}

static void t_failed_plain_fallback_marks_twin_unusable(ctest_t *test) {
    static ptwin_sys sys;
    sys = fake_sys;
    sys.map = fail_trial_and_plain;
    world = (fake_world){.page = PTWIN_KIT_PAGE, .fails_at = NEVER};
    CHECK_EQ_I64(test, ptwin_open(&twin, &sys, &world, whole), PTWIN_E_SYSTEM);
    CHECK_EQ_I64(test, twin.state, PTWIN_UNUSABLE);
    CHECK(test, ptwin_true(&twin) == NULL && ptwin_begin(&twin) == NULL);
    CHECK_EQ_I64(test, ptwin_forget(&twin), PTWIN_E_CLOSED);
    CHECK_EQ_I64(test, ptwin_close(&twin), PTWIN_E_CLOSED);
}

CTEST_SUITE("posix_twin_steps",
            {"failed_plain_fallback_marks_twin_unusable", t_failed_plain_fallback_marks_twin_unusable},
            {"each_failed_call_of_open_is_an_error", t_each_failed_call_of_open_is_an_error},
            {"after_a_failed_forget_there_is_no_trial", t_after_a_failed_forget_there_is_no_trial},
            {"no_second_trial_without_forget", t_no_second_trial_without_forget},
            {"a_failed_close_is_an_error", t_a_failed_close_is_an_error},
            {"an_area_without_two_equal_halves_is_refused", t_an_area_without_two_equal_halves_is_refused},
            {"a_system_with_other_pages_is_refused", t_a_system_with_other_pages_is_refused},
            {"a_table_with_a_hole_is_refused", t_a_table_with_a_hole_is_refused})
