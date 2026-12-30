#include "lib/ds/landblame/landblame.h"

#include <stdbool.h>
#include <stdint.h>

enum { SEARCH_HALVES = 2 };

enum { ENOUGH_MACHINES = 2 };

static bool is_question(const landblame_question *question) {
    if (question->count == 0 || question->count > LANDBLAME_STEPS || question->machines == 0) return false;
    return question->needed_reds >= LANDBLAME_FEWEST_REDS && question->needed_reds <= LANDBLAME_MOST_REDS;
}

static bool lacks_machine(const landblame_question *question, landblame_seen seen) {
    return question->machines >= ENOUGH_MACHINES && seen.red_machines < ENOUGH_MACHINES;
}

static bool is_open(const landblame_question *question, landblame_seen seen) {
    return !seen.green && (seen.reds < question->needed_reds || lacks_machine(question, seen));
}

static landblame_answer run(const landblame_question *question, landblame_kind kind, uint32_t step, landblame_seen seen) {
    bool last = seen.reds + 1u >= question->needed_reds;
    return (landblame_answer){kind, step, last && lacks_machine(question, seen)};
}

static landblame_answer run_step(const landblame_question *question, uint32_t step) {
    return run(question, LANDBLAME_RUN_STEP, step, question->steps[step]);
}

static landblame_answer judge_alone(const landblame_question *question, uint32_t step) {
    landblame_seen alone = {0};
    if (step == 1) return (landblame_answer){.kind = LANDBLAME_CHANGE, .step = step};
    if (question->alone_step == step) alone = question->alone;
    if (is_open(question, alone)) return run(question, LANDBLAME_RUN_ALONE, step, alone);
    return (landblame_answer){.kind = alone.green ? LANDBLAME_TOGETHER : LANDBLAME_CHANGE, .step = step};
}

static landblame_answer halve(const landblame_question *question) {
    uint32_t green = 0;
    uint32_t red = question->count - 1u;
    while (red - green > 1u) {
        uint32_t middle = green + (red - green) / SEARCH_HALVES;
        if (is_open(question, question->steps[middle])) return run_step(question, middle);
        if (question->steps[middle].green) green = middle;
        else red = middle;
    }
    return judge_alone(question, red);
}

landblame_answer landblame_next(const landblame_question *question) {
    uint32_t full = question->count - 1u;
    if (!is_question(question)) return (landblame_answer){.kind = LANDBLAME_NO_QUESTION};
    if (is_open(question, question->steps[full])) return run_step(question, full);
    if (question->steps[full].green) return (landblame_answer){.kind = LANDBLAME_UNSTEADY};
    if (is_open(question, question->steps[0])) return run_step(question, 0);
    if (!question->steps[0].green) return (landblame_answer){.kind = LANDBLAME_MAIN};
    return halve(question);
}
