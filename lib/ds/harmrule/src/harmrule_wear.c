#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/harmrule/harmrule.h"

enum { USED_MOST = 90, AGAIN_S = 604800 };

harmrule_wear_rule harmrule_wear_usual(void) {
    return (harmrule_wear_rule){.used_most = USED_MOST, .again_s = AGAIN_S};
}

static bool spare_is_gone(const harmrule_wear_sample *sample) {
    return sample->spare >= 0 && sample->spare <= sample->spare_least;
}

static bool grew_again(const harmrule_wear_rule *rule, harmrule_wear *wear, const harmrule_wear_sample *sample) {
    bool grows = wear->counted && sample->errors > wear->errors;
    uint64_t passed_s = sample->at_s > wear->grew_s ? sample->at_s - wear->grew_s : 0;
    bool again = grows && wear->grew && passed_s <= rule->again_s;
    if (sample->errors < 0) return false;
    wear->errors = sample->errors;
    wear->counted = true;
    if (!grows) return false;
    wear->grew = true;
    wear->grew_s = sample->at_s;
    return again;
}

harmrule_answer harmrule_wear_look(const harmrule_wear_rule *rule, harmrule_wear *wear, const harmrule_wear_sample *sample) {
    bool again = grew_again(rule, wear, sample);
    if (wear->answer.verdict == HARMRULE_FAILING) return wear->answer;
    if (spare_is_gone(sample)) wear->answer = (harmrule_answer){HARMRULE_FAILING, HARMRULE_SPARE};
    else if (again) wear->answer = (harmrule_answer){HARMRULE_FAILING, HARMRULE_ERRORS};
    else if (sample->used >= rule->used_most) wear->answer = (harmrule_answer){HARMRULE_WEARS_OUT, HARMRULE_USED_LIFE};
    else if (sample->used >= 0) wear->answer = (harmrule_answer){HARMRULE_FINE, HARMRULE_NO_CAUSE};
    return wear->answer;
}
