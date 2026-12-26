#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/landblame/landblame.h"

enum { HEAD = 5, FIGURES = 10, COUNTS = 19, MACHINES = 4, TWO = 2, GREEN_BIT = 128 };

typedef enum { OPEN, RED, GREEN } colour;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static landblame_seen seen_of(uint8_t byte) {
    return (landblame_seen){byte % FIGURES, byte / FIGURES % MACHINES, (byte & GREEN_BIT) != 0};
}

static colour colour_of(const landblame_question *question, landblame_seen seen) {
    uint32_t wanted = question->machines < TWO ? 0 : TWO;
    if (seen.green) return GREEN;
    return seen.reds >= question->needed_reds && seen.red_machines >= wanted ? RED : OPEN;
}

static colour step_colour(const landblame_question *question, uint32_t step) {
    require(step < question->count);
    return colour_of(question, question->steps[step]);
}

static colour alone_colour(const landblame_question *question, uint32_t step) {
    return question->alone_step == step ? colour_of(question, question->alone) : OPEN;
}

static void check_run(const landblame_question *question, landblame_answer answer) {
    bool alone = answer.kind == LANDBLAME_RUN_ALONE;
    landblame_seen seen = alone ? question->alone : question->steps[answer.step];
    if (alone && question->alone_step != answer.step) seen = (landblame_seen){0};
    require((alone ? alone_colour(question, answer.step) : step_colour(question, answer.step)) == OPEN);
    require(answer.other_machine == (question->machines >= TWO && seen.red_machines < TWO && seen.reds + 1u >= question->needed_reds));
}

static void check_found(const landblame_question *question, landblame_answer answer) {
    require(answer.step > 0 && step_colour(question, question->count - 1) == RED && step_colour(question, 0) == GREEN);
    require(step_colour(question, answer.step) == RED && step_colour(question, answer.step - 1) == GREEN);
    if (answer.kind == LANDBLAME_CHANGE) require(answer.step == 1 || alone_colour(question, answer.step) == RED);
    if (answer.kind == LANDBLAME_TOGETHER) require(answer.step > 1 && alone_colour(question, answer.step) == GREEN);
}

static void check(const landblame_question *question, landblame_answer answer) {
    uint32_t full = question->count - 1;
    require(answer.step < question->count);
    if (answer.kind == LANDBLAME_RUN_STEP || answer.kind == LANDBLAME_RUN_ALONE) check_run(question, answer);
    else require(!answer.other_machine);
    if (answer.kind == LANDBLAME_UNSTEADY) require(step_colour(question, full) == GREEN);
    if (answer.kind == LANDBLAME_MAIN) require(step_colour(question, full) == RED && step_colour(question, 0) == RED);
    if (answer.kind != LANDBLAME_RUN_STEP && answer.kind != LANDBLAME_UNSTEADY && answer.kind != LANDBLAME_MAIN) check_found(question, answer);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t bytes[HEAD + LANDBLAME_STEPS] = {0};
    landblame_question question;
    landblame_answer answer;
    bool good;
    memcpy(bytes, data, size < sizeof bytes ? size : sizeof bytes);
    question = (landblame_question){.count = bytes[0] % COUNTS,
                                    .machines = bytes[1] % MACHINES,
                                    .needed_reds = bytes[2] % FIGURES,
                                    .alone_step = bytes[3] % COUNTS,
                                    .alone = seen_of(bytes[4])};
    for (uint32_t step = 0; step < LANDBLAME_STEPS; step++) question.steps[step] = seen_of(bytes[HEAD + step]);
    answer = landblame_next(&question);
    good = question.count >= 1 && question.count <= LANDBLAME_STEPS && question.machines >= 1;
    good = good && question.needed_reds >= LANDBLAME_FEWEST_REDS && question.needed_reds <= LANDBLAME_MOST_REDS;
    require((answer.kind != LANDBLAME_NO_QUESTION) == good);
    if (good) check(&question, answer);
    return 0;
}
