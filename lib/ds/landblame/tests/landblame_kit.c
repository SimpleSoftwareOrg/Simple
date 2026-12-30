#include "lib/ds/landblame/tests/landblame_kit.h"

#include <string.h>

static const char step_names[LANDBLAME_STEPS + 1] = "0123456789ABCDEFG";

static bool is_run(landblame_answer answer) {
    return answer.kind == LANDBLAME_RUN_STEP || answer.kind == LANDBLAME_RUN_ALONE;
}

static void note(kit_result *result, landblame_answer answer) {
    char name[3] = {step_names[answer.step], answer.kind == LANDBLAME_RUN_ALONE ? 'a' : ' ', 0};
    if (strstr(result->runs_asked, name) == NULL) result->trees++;
    strcat(result->runs_asked, name);
    result->runs++;
}

static void enter(landblame_seen *seen, bool red, bool other_machine) {
    if (!red) {
        seen->green = true;
        return;
    }
    seen->reds++;
    if (seen->red_machines == 0 || other_machine) seen->red_machines++;
}

kit_result landblame_kit_ask(const kit_world *world, simrng_t *random) {
    landblame_question question = {.count = world->count, .machines = world->machines, .needed_reds = world->needed_reds};
    kit_result result = {.answer = landblame_next(&question)};
    while (is_run(result.answer) && result.runs < KIT_RUNS) {
        landblame_answer asked = result.answer;
        bool alone = asked.kind == LANDBLAME_RUN_ALONE;
        uint32_t chance = alone ? world->alone_red[asked.step] : world->step_red[asked.step];
        note(&result, asked);
        if (alone) question.alone_step = asked.step;
        enter(alone ? &question.alone : &question.steps[asked.step], simrng_below(random, KIT_ALWAYS) < chance, asked.other_machine);
        result.answer = landblame_next(&question);
    }
    return result;
}
