#include "lib/ds/landslow/tests/landslow_kit.h"

#include <string.h>

static const char step_names[LANDSLOW_STEPS + 1] = "0123456789ABCDEFG";

static bool is_asked(landslow_answer answer) {
    return answer.kind == LANDSLOW_ASK_ELSEWHERE || answer.kind == LANDSLOW_ASK_STEP || answer.kind == LANDSLOW_ASK_ALONE;
}

static void note(landslow_kit_result *result) {
    char name[3] = {step_names[result->answer.step], result->answer.kind == LANDSLOW_ASK_ALONE ? 'a' : ' ', 0};
    strcat(result->asked, name);
    result->questions++;
}

static void enter(landslow_seen *seen, bool late, uint32_t usual_s) {
    if (late) seen->late++;
    else seen->in_time = true;
    seen->took_s = late ? LANDSLOW_KIT_LATE_S : usual_s;
}

static void build(const landslow_kit_world *world, landslow_question *question, landslow_answer asked) {
    if (asked.kind != LANDSLOW_ASK_ALONE) {
        enter(&question->steps[asked.step], world->step_late[asked.step], LANDSLOW_KIT_STACK_S + asked.step);
        return;
    }
    question->alone_step = asked.step;
    enter(&question->alone, world->alone_late[asked.step], LANDSLOW_KIT_ALONE_S + asked.step);
}

landslow_kit_world landslow_kit_slow(uint32_t changes, uint32_t first, uint32_t second) {
    landslow_kit_world world = {.count = changes + 1u};
    for (uint32_t step = 1; step <= changes; step++) {
        world.alone_late[step] = step == first || step == second;
        world.step_late[step] = world.step_late[step - 1u] || world.alone_late[step];
    }
    return world;
}

landslow_kit_result landslow_kit_ask(const landslow_kit_world *world) {
    landslow_question question = {.count = world->count};
    landslow_kit_result result = {.answer = {.kind = LANDSLOW_ASK_STEP, .step = world->count - 1u}};
    while (is_asked(result.answer) && result.questions < LANDSLOW_KIT_QUESTIONS) {
        note(&result);
        build(world, &question, result.answer);
        result.answer = landslow_next(&question);
    }
    return result;
}
