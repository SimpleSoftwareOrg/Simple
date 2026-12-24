#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/desk/work/catalog_page/catalog_page.h"

static void t_catalog_page_pins_kinds(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_PAGE_PLAN_LOADED, 8277);
    CHECK_EQ_U64(test, WORK_PAGE_RUN_STARTED, 8278);
    CHECK_EQ_U64(test, WORK_PAGE_MOVED, 8279);
    CHECK_EQ_U64(test, WORK_PAGE_ASKED, 8280);
    CHECK_EQ_U64(test, WORK_PAGE_ANSWERED, 8281);
    CHECK_EQ_U64(test, WORK_PAGE_STOPPED, 8282);
}

static void t_catalog_page_pins_layouts(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_page_step), 8);
    CHECK_EQ_U64(test, sizeof(work_page_plan_loaded), 88);
    CHECK_EQ_U64(test, sizeof(work_page_run_started), 72);
    CHECK_EQ_U64(test, sizeof(work_page_moved), 8);
    CHECK_EQ_U64(test, sizeof(work_page_asked), 88);
    CHECK_EQ_U64(test, sizeof(work_page_stopped), 24);
    CHECK_EQ_U64(test, offsetof(work_page_plan_loaded, reserved), 84);
    CHECK_EQ_U64(test, offsetof(work_page_asked, reserved), 82);
}

static void t_catalog_page_pins_limits(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_PAGE_STEPS_MAX, WORK_STEPS_MAX);
    CHECK_EQ_U64(test, WORK_PAGE_STEPS_TAIL_MAX, 512);
    CHECK_EQ_U64(test, WORK_PAGE_WAIT_MAX_MS, 30000);
    CHECK_EQ_U64(test, WORK_PAGE_PARTS_MAX, 8);
}

CTEST_SUITE("catalog_page",
            {"pins_kinds", t_catalog_page_pins_kinds},
            {"pins_layouts", t_catalog_page_pins_layouts},
            {"pins_limits", t_catalog_page_pins_limits})
