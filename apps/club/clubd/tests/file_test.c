#include "apps/club/clubd/tests/form_kit.h"
#include "ctest/ctest.h"

static form_kit_run linked;
static form_kit_run seated;
static rootapp application;

static void t_the_seated_club_does_what_the_linked_one_does(ctest_t *test) {
    CHECK_EQ_STR(test, form_kit_take(&linked, &clubd_root_config), "served");
    CHECK_EQ_STR(test, form_kit_seat(&application, &simple_application), "ready");
    CHECK_EQ_STR(test, form_kit_take(&seated, &application.config), "served");
    CHECK_EQ_STR(test, form_kit_same(&linked, &seated), "same");
}

CTEST_SUITE("club_file", {"the_seated_club_does_what_the_linked_one_does", t_the_seated_club_does_what_the_linked_one_does})
