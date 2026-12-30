#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/landdoor/landdoor.h"

enum { START = 1, RECORD = 3, FACTS = 512, KINDS = 6, REASONS = 9, NEAR = 150, FRESH_BIT = 64, GREEN_BIT = 128 };

static landdoor g_door;
static landdoor g_before;
static landdoor g_again;
static landdoor_fact g_facts[FACTS];
static uint32_t g_accepted;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static landdoor_fact fact_of(const uint8_t *record) {
    landdoor_fact fact = {.kind = (landdoor_kind)(record[0] % KINDS), .reason = (landdoor_reason)(record[1] % REASONS)};
    fact.time_s = record[2];
    fact.question[0] = record[2] % NEAR;
    fact.fresh = (record[0] & FRESH_BIT) != 0;
    fact.green = (record[0] & GREEN_BIT) != 0;
    return fact;
}

static bool told_since_the_start(landdoor_reason reason) {
    for (uint32_t index = g_accepted; index > 0; index--) {
        const landdoor_fact *fact = &g_facts[index - 1u];
        if (fact->kind == LANDDOOR_STARTED) return false;
        if (fact->reason == reason) return fact->kind == LANDDOOR_GONE;
    }
    return false;
}

static bool waits_for(landdoor_kind opening, landdoor_reason reason) {
    for (uint32_t index = g_accepted; index > 0; index--) {
        const landdoor_fact *fact = &g_facts[index - 1u];
        if (fact->reason != reason) continue;
        if (fact->kind == opening) return false;
        if (fact->kind == LANDDOOR_BEGAN) return true;
    }
    return false;
}

static bool one_answer_open(const uint8_t *question) {
    for (uint32_t index = g_accepted; index > 0; index--) {
        const landdoor_fact *fact = &g_facts[index - 1u];
        bool same = memcmp(fact->question, question, sizeof fact->question) == 0;
        if (fact->reason != LANDDOOR_ANSWER_WITHDRAWN || fact->kind == LANDDOOR_STARTED) continue;
        if (fact->kind == LANDDOOR_PERSON_OPENED) return false;
        if (same && fact->kind == LANDDOOR_GONE) return !fact->fresh || !fact->green;
        if (same && fact->kind == LANDDOOR_BEGAN) return true;
    }
    return false;
}

static bool any_answer_open(void) {
    uint8_t question[LANDDOOR_QUESTION_BYTES] = {0};
    for (uint8_t number = 0; number < NEAR; number++) {
        question[0] = number;
        if (one_answer_open(question)) return true;
    }
    return false;
}

static void check_not_shut(void) {
    require(told_since_the_start(LANDDOOR_OTHER_WRITER) && told_since_the_start(LANDDOOR_ONE_COPY));
    require(!waits_for(LANDDOOR_PERSON_OPENED, LANDDOOR_STOPPED) && !waits_for(LANDDOOR_PERSON_OPENED, LANDDOOR_WRONG_TREE));
    require(!waits_for(LANDDOOR_GONE, LANDDOOR_OLD_NUMBER));
    require(!any_answer_open());
}

static void check_view(void) {
    landdoor_view view;
    bool only_good = false;
    landdoor_look(&g_door, &view);
    require(view.count < LANDDOOR_ROWS);
    for (uint32_t index = 1; index < view.count; index++) require(view.held[index - 1u].reason < view.held[index].reason);
    only_good = view.count == 1 && view.held[0].reason == LANDDOOR_GOOD_BEHIND;
    require((view.way == LANDDOOR_OPEN) == (view.count == 0));
    require((view.way == LANDDOOR_ONLY_REPAIRS) == only_good);
    if (view.way != LANDDOOR_SHUT) check_not_shut();
    if (view.way == LANDDOOR_OPEN) require(!waits_for(LANDDOOR_GONE, LANDDOOR_GOOD_BEHIND));
}

static void check_answers(void) {
    bool holds = g_door.rows[LANDDOOR_ANSWER_WITHDRAWN].word == LANDDOOR_HOLDS;
    require(g_door.count <= LANDDOOR_ANSWERS && holds == (g_door.count != 0 || g_door.unnamed != 0));
}

static void check_refold(void) {
    memset(&g_again, 0, sizeof g_again);
    for (uint32_t index = 0; index < g_accepted; index++) require(landdoor_apply(&g_again, &g_facts[index]) == LANDDOOR_APPLIED);
    require(memcmp(&g_again, &g_door, sizeof g_door) == 0);
}

static void step(const landdoor_fact *fact) {
    memcpy(&g_before, &g_door, sizeof g_before);
    if (landdoor_apply(&g_door, fact) != LANDDOOR_APPLIED) {
        require(memcmp(&g_door, &g_before, sizeof g_door) == 0);
        return;
    }
    memcpy(&g_before, &g_door, sizeof g_before);
    require(landdoor_apply(&g_door, fact) != LANDDOOR_APPLIED);
    require(memcmp(&g_door, &g_before, sizeof g_door) == 0);
    g_facts[g_accepted] = *fact;
    g_accepted++;
    check_answers();
    check_view();
}

static void withdraw(uint8_t answers) {
    for (uint8_t number = 0; number < answers; number++) {
        landdoor_fact fact = {.kind = LANDDOOR_BEGAN, .reason = LANDDOOR_ANSWER_WITHDRAWN, .time_s = number, .question = {number}};
        step(&fact);
    }
}

static void tell_both(void) {
    landdoor_fact writer = {.kind = LANDDOOR_GONE, .reason = LANDDOOR_OTHER_WRITER};
    landdoor_fact copy = {.kind = LANDDOOR_GONE, .reason = LANDDOOR_ONE_COPY};
    step(&writer);
    step(&copy);
}

static void begin(uint8_t choice) {
    memset(&g_door, 0, sizeof g_door);
    g_accepted = 0;
    check_view();
    if (choice < NEAR) withdraw(choice);
    if (choice >= NEAR) tell_both();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    begin(size == 0 ? 0 : data[0]);
    for (size_t at = START; at + RECORD <= size && g_accepted < FACTS; at += RECORD) {
        landdoor_fact fact = fact_of(&data[at]);
        step(&fact);
    }
    check_refold();
    return 0;
}
