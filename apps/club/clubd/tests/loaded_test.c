#include "apps/club/clubd/club_so_bytes.h"
#include "apps/club/clubd/tests/form_kit.h"
#include "apps/demo/host/tests/order_kit.h"
#include "ctest/ctest.h"

static form_kit_run linked;
static form_kit_run from_file;
static rootapp application;
static rootload load;

static void t_the_loaded_club_does_what_the_linked_one_does(ctest_t *test) {
    const order_kit_file file = {.bytes = club_so_bytes, .size = club_so_bytes_len, .number = 1};
    const rootload_place place = {.folder = order_kit_folder, .own_allowed = true};
    CHECK(test, order_kit_give(file));
    CHECK(test, rootload_ordered(&load, &place));
    CHECK_EQ_STR(test, load.sentence, "");
    CHECK_EQ_STR(test, form_kit_take(&linked, &clubd_root_config), "served");
    CHECK_EQ_STR(test, form_kit_seat(&application, load.exported), "ready");
    CHECK_EQ_STR(test, form_kit_take(&from_file, &application.config), "served");
    CHECK_EQ_STR(test, form_kit_same(&linked, &from_file), "same");
    CHECK(test, rootload_close(&load));
}

CTEST_SUITE("club_loaded", {"the_loaded_club_does_what_the_linked_one_does", t_the_loaded_club_does_what_the_linked_one_does})
