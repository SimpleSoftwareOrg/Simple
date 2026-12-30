#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/clubd_root.h"
#include "apps/club/clubd/tests/form_kit.h"
#include "lib/drv/rootload/rootload.h"

static form_kit_run linked;
static form_kit_run from_file;
static rootapp application;
static rootload load;

static bool step_is(const char *step, const char *said, const char *wanted) {
    bool good = strcmp(said, wanted) == 0;
    if (!good) (void)fprintf(stderr, "club_forms: %s: %s\n", step, said);
    return good;
}

int main(int count, char **words) {
    rootload_place place = {.own_allowed = true};
    if (count != 2) {
        (void)fprintf(stderr, "usage: club_forms FOLDER\n");
        return 2;
    }
    place.folder = words[1];
    if (!rootload_ordered(&load, &place)) {
        (void)fprintf(stderr, "club_forms: the file: %s\n", load.sentence);
        return 1;
    }
    if (!step_is("the linked club", form_kit_take(&linked, &clubd_root_config), "served")) return 1;
    if (!step_is("the file's place", form_kit_seat(&application, load.exported), "ready")) return 1;
    if (!step_is("the club from the file", form_kit_take(&from_file, &application.config), "served")) return 1;
    if (!step_is("the two clubs", form_kit_same(&linked, &from_file), "same")) return 1;
    (void)printf("%d pages, %d answers to an owner (%zu allowed), the events and the states: the same\n", (int)FORM_KIT_LOOKS, (int)FORM_KIT_CALLS,
                 linked.allowed);
    return 0;
}
