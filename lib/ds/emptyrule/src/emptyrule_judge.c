#include "lib/ds/emptyrule/emptyrule.h"

#include <stdbool.h>
#include <stdint.h>

enum { SPLIT_HALVES = 2 };

static uint64_t plus(uint64_t left, uint64_t right) {
    return left <= UINT64_MAX - right ? left + right : UINT64_MAX;
}

static uint32_t known_up_to(const emptyrule_question *question, uint64_t share_ppm) {
    uint32_t known = 0;
    for (uint32_t index = 0; index < question->count; index++) {
        const emptyrule_need *need = &question->needs[index];
        if (need->known && need->share_ppm <= share_ppm) known++;
    }
    return known;
}

static uint64_t middle_of(const emptyrule_question *question, uint32_t known) {
    uint64_t least = 0;
    uint64_t most = UINT64_MAX;
    while (least < most) {
        uint64_t half = least + (most - least) / SPLIT_HALVES;
        if (known_up_to(question, half) > (known - 1u) / SPLIT_HALVES) most = half;
        else least = half + 1u;
    }
    return least;
}

static bool sum_work(const emptyrule_question *question, emptyrule_answer *answer) {
    uint32_t known = known_up_to(question, UINT64_MAX);
    uint64_t middle_ppm = known > 0 ? middle_of(question, known) : 0;
    answer->guessed = question->count - known;
    if (known == 0 && question->count > 0) return false;
    for (uint32_t index = 0; index < question->count; index++) {
        const emptyrule_need *need = &question->needs[index];
        answer->needed_ppm = plus(answer->needed_ppm, need->known ? need->share_ppm : middle_ppm);
    }
    return true;
}

static uint64_t rest_of(const emptyrule_limit *limit) {
    return limit->empty || limit->used_ppm >= EMPTYRULE_WHOLE_PPM ? 0 : EMPTYRULE_WHOLE_PPM - limit->used_ppm;
}

static bool is_doubtful(const emptyrule_limit *limit) {
    return limit->stale || (!limit->used_known && !limit->empty);
}

static void put_enough(emptyrule_answer *answer) {
    answer->verdict = EMPTYRULE_ENOUGH;
    answer->fits_ppm = answer->needed_ppm;
}

static void put_end(const emptyrule_question *question, emptyrule_answer *answer) {
    const emptyrule_limit *limit = &question->limit;
    emptyrule_time now = {true, question->now_ms};
    emptyrule_time early = rest_of(limit) == 0 ? now : limit->early_end;
    emptyrule_time late = rest_of(limit) == 0 ? now : limit->late_end;
    bool mostly_guessed = answer->guessed > question->count - answer->guessed;
    bool sure = late.known && late.at_ms < limit->reset.at_ms && !mostly_guessed;
    if (!early.known) return;
    if (early.at_ms >= limit->reset.at_ms) {
        put_enough(answer);
        return;
    }
    answer->verdict = sure ? EMPTYRULE_WILL_BE_EMPTY : EMPTYRULE_MAY_BE_EMPTY;
    answer->fits_ppm = rest_of(limit);
    answer->early_end = early;
    answer->late_end = late;
}

emptyrule_answer emptyrule_judge(const emptyrule_question *question) {
    emptyrule_answer answer = {.verdict = EMPTYRULE_CANNOT_TELL};
    const emptyrule_limit *limit = &question->limit;
    bool ahead = limit->reset.known && limit->reset.at_ms > question->now_ms;
    bool summed = sum_work(question, &answer);
    if (ahead) answer.reset = limit->reset;
    if (is_doubtful(limit) || !ahead || !summed) return answer;
    if (answer.needed_ppm <= rest_of(limit)) put_enough(&answer);
    else put_end(question, &answer);
    return answer;
}
