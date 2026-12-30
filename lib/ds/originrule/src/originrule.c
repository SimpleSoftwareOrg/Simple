#include "lib/ds/originrule/originrule.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

static originrule_origin known(originrule_origin origin) {
    bool listed = origin >= ORIGINRULE_OWNER && origin <= ORIGINRULE_FOREIGN;
    return listed ? origin : ORIGINRULE_FOREIGN;
}

originrule_origin originrule_worst(originrule_origin left, originrule_origin right) {
    originrule_origin one = known(left);
    originrule_origin other = known(right);
    return one > other ? one : other;
}

originrule_origin originrule_agreed(originrule_origin origin, const originrule_yes *yes) {
    static const uint8_t nothing[ORIGINRULE_DIGEST_BYTES] = {0};
    bool person = yes->person == ORIGINRULE_OWNER || yes->person == ORIGINRULE_USER;
    bool same = memcmp(yes->shown, yes->text, ORIGINRULE_DIGEST_BYTES) == 0;
    bool filled = memcmp(yes->shown, nothing, ORIGINRULE_DIGEST_BYTES) != 0;
    originrule_origin now = known(origin);
    return person && same && filled && yes->person < now ? yes->person : now;
}

uint32_t originrule_logins(originrule_origin origin) {
    uint32_t both = ORIGINRULE_LOGIN_PLAN | ORIGINRULE_LOGIN_KEY;
    return known(origin) == ORIGINRULE_FOREIGN ? ORIGINRULE_LOGIN_KEY : both;
}

originrule_verdict originrule_may(const originrule_question *question) {
    bool foreign = known(question->worst) == ORIGINRULE_FOREIGN;
    bool content = question->content != ORIGINRULE_CONTENT_NONE;
    bool way_out = question->outside != ORIGINRULE_OUTSIDE_NONE && question->outside != ORIGINRULE_OUTSIDE_CHECKED;
    if (question->login != ORIGINRULE_LOGIN_PLAN && question->login != ORIGINRULE_LOGIN_KEY) return ORIGINRULE_NO_LOGIN;
    if (foreign && content && way_out) return ORIGINRULE_ALL_THREE;
    if (foreign && question->login == ORIGINRULE_LOGIN_PLAN) return ORIGINRULE_NEEDS_KEY;
    return ORIGINRULE_YES;
}
