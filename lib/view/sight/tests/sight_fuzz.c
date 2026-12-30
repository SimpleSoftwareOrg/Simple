#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/sight/tests/sight_kit.h"

enum { KINDS = 13, WHOS = 5, PEOPLE = 3, LIST = 3 };

typedef struct fuzz_input {
    uint8_t kind;
    uint8_t who;
    uint8_t person;
    uint8_t whose;
    uint8_t facts[SIGHT_KIT_FACTS];
    uint8_t list[LIST];
    uint8_t count;
} fuzz_input;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool plain_shared(const sight_thing *thing, uint32_t person) {
    bool found = false;
    for (uint32_t left = thing->shared_count; left > 0; left--) found = found || thing->shared_with[left - 1] == person;
    return found;
}

static void plain_facts(const sight_asker *asker, const sight_thing *thing, bool holds[SIGHT_KIT_FACTS]) {
    bool person = asker->who != SIGHT_AGENT;
    holds[SIGHT_KIT_NOTHING] = true;
    holds[SIGHT_KIT_OWN] = person && thing->whose == asker->person;
    holds[SIGHT_KIT_SHARED] = person && plain_shared(thing, asker->person);
    holds[SIGHT_KIT_OF_TASK] = thing->of_task;
    holds[SIGHT_KIT_OF_PROJECT] = thing->of_project;
    holds[SIGHT_KIT_MAY_USE] = thing->may_use;
    holds[SIGHT_KIT_WITH_REASON] = thing->with_reason;
}

static bool plain_known(const sight_asker *asker, const sight_thing *thing) {
    if (thing->kind == 0 || thing->kind > SIGHT_ROWS) return false;
    if (asker->who == 0 || asker->who > SIGHT_ASKERS) return false;
    return asker->who == SIGHT_AGENT || asker->person != 0;
}

static sight_answer plain_see(const sight_asker *asker, const sight_thing *thing) {
    bool holds[SIGHT_KIT_FACTS];
    sight_answer best = SIGHT_NOT_AT_ALL;
    if (!plain_known(asker, thing)) return best;
    plain_facts(asker, thing, holds);
    const char *signs = sight_kit_wanted[thing->kind - 1][asker->who - 1];
    for (uint32_t fact = 0; fact < SIGHT_KIT_FACTS; fact++) {
        sight_answer answer = sight_kit_answer(signs[fact]);
        if (holds[fact] && answer > best) best = answer;
    }
    return best;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {0};
    uint32_t list[LIST];
    memcpy(&input, data, size < sizeof input ? size : sizeof input);
    for (uint32_t index = 0; index < LIST; index++) list[index] = input.list[index] % PEOPLE;
    const sight_asker asker = {.person = input.person % PEOPLE, .who = (sight_who)(input.who % WHOS)};
    const sight_thing thing = {
        .shared_with = list,
        .shared_count = input.count % (LIST + 1),
        .whose = input.whose % PEOPLE,
        .kind = (sight_kind)(input.kind % KINDS),
        .of_task = input.facts[SIGHT_KIT_OF_TASK] % 2 != 0,
        .of_project = input.facts[SIGHT_KIT_OF_PROJECT] % 2 != 0,
        .may_use = input.facts[SIGHT_KIT_MAY_USE] % 2 != 0,
        .with_reason = input.facts[SIGHT_KIT_WITH_REASON] % 2 != 0,
    };
    if (sight_see(&sight_first, &asker, &thing) != plain_see(&asker, &thing)) abort();
    return 0;
}
