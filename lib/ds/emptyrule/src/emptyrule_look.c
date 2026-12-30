#include <stdbool.h>

#include "lib/ds/emptyrule/emptyrule.h"

emptyrule_answer emptyrule_look(emptyrule_state *state, const emptyrule_question *question) {
    emptyrule_answer answer = emptyrule_judge(question);
    bool same = answer.verdict == state->shown.verdict;
    bool twice = answer.verdict == state->before;
    bool in_doubt = answer.verdict == EMPTYRULE_CANNOT_TELL && state->shown.verdict == EMPTYRULE_ENOUGH;
    if (same || twice || in_doubt) state->shown = answer;
    state->before = answer.verdict;
    return state->shown;
}
