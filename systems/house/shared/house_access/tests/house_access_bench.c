#include <string.h>

#include "systems/house/shared/house_access/tests/house_access_bench.h"

enum { BENCH_CASES = 4, BENCH_TODAY = 100 };

static house_case_facts cases[BENCH_CASES];

house_caller house_bench_owner(void) {
    house_caller caller = {.person = 7, .caller_class = 1, .role = 2, .active = true, .door = false};
    return caller;
}

house_caller house_bench_staff(uint32_t person) {
    house_caller caller = {.person = person, .caller_class = 1, .role = 1, .active = true, .door = false};
    return caller;
}

house_case_facts *house_bench_case(uint32_t slot, uint32_t case_id) {
    house_case_facts *target = &cases[slot % BENCH_CASES];
    memset(target, 0, sizeof *target);
    target->case_id = case_id;
    return target;
}

void house_bench_grant(house_case_facts *target, uint32_t person, uint8_t level) {
    house_grant grant = {.person = person, .end_day = 0, .level = level, .ends = false};
    if (target->grant_count < HOUSE_GRANTS_MAX) target->grants[target->grant_count] = grant;
    target->grant_count++;
}

void house_bench_grant_until(house_case_facts *target, uint32_t person, uint8_t level, int32_t end_day) {
    house_grant grant = {.person = person, .end_day = end_day, .level = level, .ends = true};
    if (target->grant_count < HOUSE_GRANTS_MAX) target->grants[target->grant_count] = grant;
    target->grant_count++;
}

house_verdict house_bench_on_case(const house_caller *caller, uint8_t action, const house_case_facts *target, int32_t today) {
    house_case_ask ask = {.target = target, .profile = NULL, .today = today, .action = action};
    ask.grant.person = 11;
    ask.grant.level = 1;
    return house_access_case(caller, &ask);
}

house_verdict house_bench_on_profile(const house_caller *caller, uint8_t action, const house_profile_facts *profile) {
    house_case_ask ask = {.target = NULL, .profile = profile, .today = BENCH_TODAY, .action = action};
    return house_access_case(caller, &ask);
}

house_verdict house_bench_get_media(const house_caller *caller, const house_media_facts *media) {
    house_media_ask ask = {.media = media, .destination = NULL, .today = BENCH_TODAY, .into = 0};
    return house_access_media_get(caller, &ask);
}

house_verdict house_bench_attach(const house_caller *caller, const house_media_facts *media, uint8_t into,
                           const house_case_facts *destination) {
    house_media_ask ask = {.media = media, .destination = destination, .today = BENCH_TODAY, .into = into};
    return house_access_media_attach(caller, &ask);
}

house_verdict house_bench_knowhow(const house_caller *caller, uint8_t action, const house_article_facts *article) {
    house_knowhow_ask ask = {.article = article, .action = action};
    return house_access_knowhow(caller, &ask);
}

bool house_bench_is(house_verdict verdict, uint8_t answer, uint8_t audit) {
    return verdict.answer == answer && verdict.audit == audit;
}
