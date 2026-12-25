#include "ctest/ctest.h"
#include "lib/view/sight/tests/sight_kit.h"

static void each_cell(ctest_t *test, sight_kind kind) {
    for (uint32_t place = 0; place < SIGHT_ASKERS; place++) {
        const sight_asker asker = {.person = SIGHT_KIT_ME, .who = (sight_who)(place + SIGHT_OWNER)};
        const char *wanted = sight_kit_wanted[kind - SIGHT_WORK][place];
        for (uint32_t fact = 0; fact < SIGHT_KIT_FACTS; fact++) {
            const sight_thing thing = sight_kit_thing(kind, fact);
            CHECK_EQ_U64(test, sight_see(&sight_first, &asker, &thing), sight_kit_answer(wanted[fact]));
        }
    }
}

static void each_cell_of_work(ctest_t *test) {
    each_cell(test, SIGHT_WORK);
}

static void each_cell_of_versions(ctest_t *test) {
    each_cell(test, SIGHT_VERSION);
}

static void each_cell_of_accounts(ctest_t *test) {
    each_cell(test, SIGHT_ACCOUNT);
}

static void each_cell_of_machines(ctest_t *test) {
    each_cell(test, SIGHT_MACHINE);
}

static void each_cell_of_people(ctest_t *test) {
    each_cell(test, SIGHT_PERSON);
}

static void each_cell_of_key_names(ctest_t *test) {
    each_cell(test, SIGHT_KEY_NAME);
}

static void each_cell_of_contents(ctest_t *test) {
    each_cell(test, SIGHT_CONTENT);
}

static void each_cell_of_reports(ctest_t *test) {
    each_cell(test, SIGHT_REPORT);
}

static void each_cell_of_team_documents(ctest_t *test) {
    each_cell(test, SIGHT_TEAM_DOCUMENT);
}

static void each_cell_of_owner_documents(ctest_t *test) {
    each_cell(test, SIGHT_OWNER_DOCUMENT);
}

CTEST_SUITE("sight_cells", {"each_cell_of_work", each_cell_of_work},
            {"each_cell_of_versions", each_cell_of_versions},
            {"each_cell_of_accounts", each_cell_of_accounts},
            {"each_cell_of_machines", each_cell_of_machines},
            {"each_cell_of_people", each_cell_of_people},
            {"each_cell_of_key_names", each_cell_of_key_names},
            {"each_cell_of_contents", each_cell_of_contents},
            {"each_cell_of_reports", each_cell_of_reports},
            {"each_cell_of_team_documents", each_cell_of_team_documents},
            {"each_cell_of_owner_documents", each_cell_of_owner_documents})
