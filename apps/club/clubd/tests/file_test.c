#include <stdio.h>
#include <stdlib.h>

#include "apps/club/clubd/tests/form_kit.h"
#include "ctest/ctest.h"
#include "lib/drv/rootload/rootload.h"

static form_kit_run linked;
static form_kit_run seated;
static rootapp application;
static rootload load;

static const rootapp_export *asked_for(ctest_t *test) {
    const rootload_place place = {.folder = getenv("CLUB_APP_FOLDER"), .own_allowed = true};
    if (place.folder == NULL) return &simple_application;
    CHECK(test, rootload_ordered(&load, &place));
    CHECK_EQ_STR(test, load.sentence, "");
    CHECK(test, printf("the application is %s\n", load.label) > 0);
    return load.exported;
}

static void t_the_seated_club_does_what_the_linked_one_does(ctest_t *test) {
    const rootapp_export *exported = asked_for(test);
    CHECK_EQ_STR(test, form_kit_take(&linked, &clubd_root_config), "served");
    CHECK_EQ_STR(test, form_kit_seat(&application, exported), "ready");
    CHECK_EQ_STR(test, form_kit_take(&seated, &application.config), "served");
    CHECK_EQ_STR(test, form_kit_same(&linked, &seated), "same");
}

CTEST_SUITE("club_file", {"the_seated_club_does_what_the_linked_one_does", t_the_seated_club_does_what_the_linked_one_does})
