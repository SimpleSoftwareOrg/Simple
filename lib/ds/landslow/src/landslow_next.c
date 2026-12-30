#include "lib/ds/landslow/landslow.h"

#include <stdbool.h>
#include <stdint.h>

enum { SEARCH_HALVES = 2 };

static bool is_open(landslow_seen seen) {
    return seen.late == 0 && !seen.in_time;
}

static bool is_question(const landslow_question *question) {
    if (question->count == 0 || question->count > LANDSLOW_STEPS) return false;
    return !is_open(question->steps[question->count - 1u]);
}

static landslow_answer ask(landslow_kind kind, uint32_t step) {
    return (landslow_answer){.kind = kind, .step = step};
}

static landslow_answer measured(const landslow_question *question, landslow_kind kind, uint32_t step) {
    landslow_answer answer = ask(kind, step);
    answer.with_s = question->steps[step].took_s;
    answer.before_s = question->steps[step - 1u].took_s;
    answer.alone_s = question->alone.took_s;
    return answer;
}

static landslow_answer judge_alone(const landslow_question *question, uint32_t step) {
    if (question->alone_step != step || is_open(question->alone)) return ask(LANDSLOW_ASK_ALONE, step);
    return measured(question, question->alone.in_time ? LANDSLOW_TOGETHER : LANDSLOW_SET_ASIDE, step);
}

static landslow_answer halve(const landslow_question *question) {
    uint32_t before = 0;
    uint32_t late = question->count - 1u;
    while (late - before > 1u) {
        uint32_t middle = before + (late - before) / SEARCH_HALVES;
        if (is_open(question->steps[middle])) return ask(LANDSLOW_ASK_STEP, middle);
        if (question->steps[middle].in_time) before = middle;
        else late = middle;
    }
    return judge_alone(question, late);
}

landslow_answer landslow_next(const landslow_question *question) {
    uint32_t full = question->count - 1u;
    if (!is_question(question)) return ask(LANDSLOW_NO_QUESTION, 0);
    if (question->steps[full].in_time) return ask(LANDSLOW_IN_TIME, 0);
    if (question->steps[full].late < LANDSLOW_LATES) return ask(LANDSLOW_ASK_ELSEWHERE, full);
    if (is_open(question->steps[0])) return ask(LANDSLOW_ASK_STEP, 0);
    if (!question->steps[0].in_time) return ask(LANDSLOW_LATEST_SLOW, 0);
    return halve(question);
}
