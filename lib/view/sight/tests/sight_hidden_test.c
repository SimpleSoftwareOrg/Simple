#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/view/sight/tests/sight_kit.h"

enum { NEW_KIND = SIGHT_ROWS + 1, BAD_ASKERS = 3 };

static const sight_asker g_member = {.person = SIGHT_KIT_ME, .who = SIGHT_MEMBER};
static const sight_asker g_agent = {.person = SIGHT_KIT_ME, .who = SIGHT_AGENT};

static void looks_unknown(ctest_t *test, const sight_asker *asker, sight_kind kind) {
    const sight_thing hidden = sight_kit_thing(kind, SIGHT_KIT_NOTHING);
    const sight_answer unknown = sight_see(&sight_first, asker, NULL);
    CHECK_EQ_U64(test, unknown, SIGHT_NOT_AT_ALL);
    CHECK_EQ_U64(test, sight_see(&sight_first, asker, &hidden), unknown);
}

static void hidden_and_unknown_give_the_same_answer(ctest_t *test) {
    static const sight_kind member[] = {SIGHT_WORK, SIGHT_VERSION, SIGHT_ACCOUNT, SIGHT_MACHINE, SIGHT_PERSON,
                                        SIGHT_KEY_NAME, SIGHT_CONTENT, SIGHT_REPORT, SIGHT_TEAM_DOCUMENT, SIGHT_OWNER_DOCUMENT};
    static const sight_kind agent[] = {SIGHT_WORK, SIGHT_ACCOUNT, SIGHT_PERSON, SIGHT_KEY_NAME,
                                       SIGHT_REPORT, SIGHT_TEAM_DOCUMENT, SIGHT_OWNER_DOCUMENT};
    for (size_t index = 0; index < sizeof member / sizeof member[0]; index++) looks_unknown(test, &g_member, member[index]);
    for (size_t index = 0; index < sizeof agent / sizeof agent[0]; index++) looks_unknown(test, &g_agent, agent[index]);
}

static void sees(ctest_t *test, const sight_table *table, sight_kind kind, const sight_answer *wanted) {
    const sight_thing thing = sight_kit_all(kind);
    for (uint32_t place = 0; place < SIGHT_ASKERS; place++) {
        const sight_asker asker = {.person = SIGHT_KIT_ME, .who = (sight_who)(place + SIGHT_OWNER)};
        CHECK_EQ_U64(test, sight_see(table, &asker, &thing), wanted[place]);
    }
}

static void a_new_kind_of_thing_is_hidden_until_it_has_a_row(ctest_t *test) {
    static const sight_answer none[SIGHT_ASKERS] = {SIGHT_NOT_AT_ALL, SIGHT_NOT_AT_ALL, SIGHT_NOT_AT_ALL};
    static const sight_answer row[SIGHT_ASKERS] = {SIGHT_WHOLE, SIGHT_NOT_AT_ALL, SIGHT_WITHOUT_CONTENT};
    sight_row rows[NEW_KIND];
    for (uint32_t index = 0; index < SIGHT_ROWS; index++) rows[index] = sight_first.rows[index];
    rows[SIGHT_ROWS] = (sight_row){(sight_kind)NEW_KIND, {{SIGHT_ALWAYS, 0}, {0, 0}, {0, SIGHT_ALWAYS}}};
    sees(test, &sight_first, (sight_kind)NEW_KIND, none);
    sees(test, &(sight_table){.rows = rows, .count = SIGHT_ROWS}, (sight_kind)NEW_KIND, none);
    sees(test, &(sight_table){.rows = rows, .count = NEW_KIND}, (sight_kind)NEW_KIND, row);
    sees(test, &sight_first, (sight_kind)0, none);
    sees(test, &(sight_table){.rows = NULL, .count = 0}, SIGHT_VERSION, none);
}

static void an_unknown_asker_sees_nothing(ctest_t *test) {
    static const uint32_t bad[BAD_ASKERS] = {0, SIGHT_ASKERS + 1, UINT32_MAX};
    for (uint32_t index = 0; index < BAD_ASKERS; index++) {
        const sight_asker asker = {.person = SIGHT_KIT_ME, .who = (sight_who)bad[index]};
        for (uint32_t kind = SIGHT_WORK; kind <= SIGHT_OWNER_DOCUMENT; kind++) {
            const sight_thing thing = sight_kit_all((sight_kind)kind);
            CHECK_EQ_U64(test, sight_see(&sight_first, &asker, &thing), SIGHT_NOT_AT_ALL);
        }
    }
}

static void a_person_without_a_number_sees_nothing(ctest_t *test) {
    static const uint32_t nobody[] = {0};
    const sight_thing machine = sight_kit_all(SIGHT_MACHINE);
    const sight_thing work = {.shared_with = nobody, .shared_count = 1, .whose = 0, .kind = SIGHT_WORK};
    const sight_thing version = sight_kit_all(SIGHT_VERSION);
    CHECK_EQ_U64(test, sight_see(&sight_first, &(sight_asker){.who = SIGHT_OWNER}, &machine), SIGHT_NOT_AT_ALL);
    CHECK_EQ_U64(test, sight_see(&sight_first, &(sight_asker){.who = SIGHT_MEMBER}, &work), SIGHT_NOT_AT_ALL);
    CHECK_EQ_U64(test, sight_see(&sight_first, &(sight_asker){.who = SIGHT_MEMBER}, &version), SIGHT_NOT_AT_ALL);
}

static void an_agent_needs_no_number(ctest_t *test) {
    const sight_asker agent = {.person = 0, .who = SIGHT_AGENT};
    const sight_thing version = sight_kit_thing(SIGHT_VERSION, SIGHT_KIT_NOTHING);
    const sight_thing work = sight_kit_thing(SIGHT_WORK, SIGHT_KIT_OF_TASK);
    CHECK_EQ_U64(test, sight_see(&sight_first, &agent, &version), SIGHT_WHOLE);
    CHECK_EQ_U64(test, sight_see(&sight_first, &agent, &work), SIGHT_WHOLE);
}

static void an_agent_is_never_the_person(ctest_t *test) {
    static const sight_row row = {SIGHT_WORK, {{0, 0}, {0, 0}, {SIGHT_OWN | SIGHT_SHARED, 0}}};
    const sight_table table = {.rows = &row, .count = 1};
    const sight_thing thing = sight_kit_all(SIGHT_WORK);
    CHECK_EQ_U64(test, sight_see(&table, &g_agent, &thing), SIGHT_NOT_AT_ALL);
}

static void shared_with_others_is_not_shared_with_me(ctest_t *test) {
    static const uint32_t people[] = {5, 22, SIGHT_KIT_ME};
    static const sight_answer wanted[] = {SIGHT_NOT_AT_ALL, SIGHT_NOT_AT_ALL, SIGHT_NOT_AT_ALL, SIGHT_WHOLE};
    for (uint32_t count = 0; count < sizeof wanted / sizeof wanted[0]; count++) {
        const sight_thing thing = {
            .shared_with = count == 0 ? NULL : people, .shared_count = count, .whose = SIGHT_KIT_OTHER, .kind = SIGHT_WORK};
        CHECK_EQ_U64(test, sight_see(&sight_first, &g_member, &thing), wanted[count]);
    }
}

static void the_first_row_of_a_kind_counts(ctest_t *test) {
    static const sight_row rows[] = {{SIGHT_WORK, {{0, SIGHT_ALWAYS}, {0, 0}, {0, 0}}}, {SIGHT_WORK, {{SIGHT_ALWAYS, 0}, {0, 0}, {0, 0}}}};
    const sight_table table = {.rows = rows, .count = 2};
    const sight_asker owner = {.person = SIGHT_KIT_ME, .who = SIGHT_OWNER};
    const sight_thing thing = sight_kit_all(SIGHT_WORK);
    CHECK_EQ_U64(test, sight_see(&table, &owner, &thing), SIGHT_WITHOUT_CONTENT);
}

static void without_content_needs_a_fact_of_its_set(ctest_t *test) {
    static const sight_row row = {SIGHT_WORK, {{0, 0}, {SIGHT_OF_TASK, SIGHT_OWN | SIGHT_OF_PROJECT}, {0, 0}}};
    static const char wanted[] = "nsnwsnn";
    const sight_table table = {.rows = &row, .count = 1};
    for (uint32_t fact = 0; fact < SIGHT_KIT_FACTS; fact++) {
        const sight_thing thing = sight_kit_thing(SIGHT_WORK, fact);
        CHECK_EQ_U64(test, sight_see(&table, &g_member, &thing), sight_kit_answer(wanted[fact]));
    }
}

CTEST_SUITE("sight_hidden", {"hidden_and_unknown_give_the_same_answer", hidden_and_unknown_give_the_same_answer},
            {"a_new_kind_of_thing_is_hidden_until_it_has_a_row", a_new_kind_of_thing_is_hidden_until_it_has_a_row},
            {"an_unknown_asker_sees_nothing", an_unknown_asker_sees_nothing},
            {"a_person_without_a_number_sees_nothing", a_person_without_a_number_sees_nothing},
            {"an_agent_needs_no_number", an_agent_needs_no_number},
            {"an_agent_is_never_the_person", an_agent_is_never_the_person},
            {"shared_with_others_is_not_shared_with_me", shared_with_others_is_not_shared_with_me},
            {"the_first_row_of_a_kind_counts", the_first_row_of_a_kind_counts},
            {"without_content_needs_a_fact_of_its_set", without_content_needs_a_fact_of_its_set})
