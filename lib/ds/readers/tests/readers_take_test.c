#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/readers/readers.h"
#include "lib/ds/readers/tests/readers_kit.h"

enum { READER = 6, OTHER_MODEL = 12, OUTSIDE_ROLE = 9 };

static readers_answer g_answer;

static const readers_task g_part = {.role = READERS_PART, .count = 2};
static const readers_task g_whole = {.role = READERS_WHOLE, .count = 4, .other_model = true};
static const readers_task g_owner = {.role = READERS_OWNER, .count = 4};

static readers_who agent(uint64_t number, uint32_t model) {
    return (readers_who){.number = number, .model = model};
}

static readers_who person(uint64_t number, uint32_t model) {
    return (readers_who){.number = number, .model = model, .person = true};
}

static bool takes(const readers_task *task, readers_who author, readers_who who) {
    return readers_may_take(task, &author, &who);
}

static void nothing_for_the_author(ctest_t *test, uint32_t tasks) {
    readers_who same = person(READERS_KIT_AUTHOR, OTHER_MODEL);
    same.owner = true;
    CHECK_EQ_U64(test, g_answer.count, tasks);
    for (uint32_t index = 0; index < g_answer.count; index++) {
        CHECK(test, !takes(&g_answer.tasks[index], readers_kit_author(), same));
    }
}

static void t_the_author_is_never_a_reader(ctest_t *test) {
    readers_change facts = readers_kit_change(4);
    facts.guards = READERS_GUARDS_LOOSER;
    (void)readers_of_change(&facts, &g_answer);
    nothing_for_the_author(test, 4);
    (void)readers_of_design(&facts.author, 9, &g_answer);
    nothing_for_the_author(test, 3);
}

static void t_nobody_reads_without_a_number(ctest_t *test) {
    CHECK(test, !takes(&g_part, readers_kit_author(), agent(0, OTHER_MODEL)));
    CHECK(test, !takes(&g_part, agent(0, READERS_KIT_MODEL), agent(READER, OTHER_MODEL)));
}

static void t_a_task_without_a_role_is_nobodys(ctest_t *test) {
    readers_task task = {.count = 1};
    CHECK(test, !takes(&task, readers_kit_author(), agent(READER, OTHER_MODEL)));
    task.role = (readers_role)OUTSIDE_ROLE;
    CHECK(test, !takes(&task, readers_kit_author(), agent(READER, OTHER_MODEL)));
}

static void t_another_model_reads_the_whole(ctest_t *test) {
    CHECK(test, !takes(&g_whole, readers_kit_author(), agent(READER, READERS_KIT_MODEL)));
    CHECK(test, takes(&g_whole, readers_kit_author(), agent(READER, OTHER_MODEL)));
    CHECK(test, takes(&g_whole, readers_kit_author(), person(READER, 0)));
    CHECK(test, takes(&g_whole, readers_kit_author(), person(READER, READERS_KIT_MODEL)));
    CHECK(test, takes(&g_part, readers_kit_author(), agent(READER, READERS_KIT_MODEL)));
    CHECK(test, takes(&g_part, readers_kit_author(), agent(READER, 0)));
}

static void t_a_person_is_another_model_for_everybody(ctest_t *test) {
    CHECK(test, takes(&g_whole, person(READERS_KIT_AUTHOR, 0), person(READER, 0)));
    CHECK(test, takes(&g_whole, person(READERS_KIT_AUTHOR, 0), agent(READER, OTHER_MODEL)));
    CHECK(test, takes(&g_whole, person(READERS_KIT_AUTHOR, OTHER_MODEL), agent(READER, OTHER_MODEL)));
}

static void t_an_unknown_model_does_not_read_the_whole(ctest_t *test) {
    CHECK(test, !takes(&g_whole, readers_kit_author(), agent(READER, 0)));
    CHECK(test, !takes(&g_whole, person(READERS_KIT_AUTHOR, 0), agent(READER, 0)));
    CHECK(test, !takes(&g_whole, agent(READERS_KIT_AUTHOR, 0), agent(READER, OTHER_MODEL)));
    CHECK(test, takes(&g_whole, agent(READERS_KIT_AUTHOR, 0), person(READER, 0)));
}

static void t_only_an_owner_reads_as_owner(ctest_t *test) {
    readers_who owner = person(READER, 0);
    readers_who program = agent(READER, OTHER_MODEL);
    owner.owner = true;
    program.owner = true;
    CHECK(test, !takes(&g_owner, readers_kit_author(), person(READER, 0)));
    CHECK(test, takes(&g_owner, readers_kit_author(), owner));
    CHECK(test, !takes(&g_owner, readers_kit_author(), program));
}

static void t_without_an_author_there_is_no_list(ctest_t *test) {
    static const readers_answer nobody = {.rc = READERS_NO_AUTHOR};
    readers_change facts = readers_kit_change(4);
    facts.author.number = 0;
    CHECK_EQ_U64(test, readers_of_change(&facts, &g_answer), READERS_NO_AUTHOR);
    CHECK_EQ_MEM(test, &g_answer, sizeof g_answer, &nobody, sizeof nobody);
    CHECK_EQ_U64(test, readers_of_design(&facts.author, 9, &g_answer), READERS_NO_AUTHOR);
    CHECK_EQ_MEM(test, &g_answer, sizeof g_answer, &nobody, sizeof nobody);
}

CTEST_SUITE("readers_take",
            {"the_author_is_never_a_reader", t_the_author_is_never_a_reader},
            {"nobody_reads_without_a_number", t_nobody_reads_without_a_number},
            {"a_task_without_a_role_is_nobodys", t_a_task_without_a_role_is_nobodys},
            {"another_model_reads_the_whole", t_another_model_reads_the_whole},
            {"a_person_is_another_model_for_everybody", t_a_person_is_another_model_for_everybody},
            {"an_unknown_model_does_not_read_the_whole", t_an_unknown_model_does_not_read_the_whole},
            {"only_an_owner_reads_as_owner", t_only_an_owner_reads_as_owner},
            {"without_an_author_there_is_no_list", t_without_an_author_there_is_no_list})
