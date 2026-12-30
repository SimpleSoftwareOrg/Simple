#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/relguard/relguard.h"
#include "lib/ds/relguard/src/relguard_internal.h"

static uint32_t needed_for(const relguard *guard, const relguard_figure *figure) {
    bool own = figure->named && figure->least_total > guard->rule.judged_total;
    return own ? figure->least_total : guard->rule.judged_total;
}

static bool got_worse(const relguard *guard, const relguard_figure *figure) {
    uint64_t by_factor = relguard_share_reaches(figure, guard->rule.judged_factor);
    uint64_t by_cases = relguard_share_reaches(figure, RELGUARD_HUNDRED) + guard->rule.judged_cases;
    uint64_t cases = figure->sums[RELGUARD_NEW].cases;
    if (cases < (by_factor > by_cases ? by_factor : by_cases)) return false;
    return relguard_beyond_chance(figure, cases, guard->rule.judged_apart);
}

static relguard_fact fact_of(const relguard *guard, const relguard_figure *figure) {
    if (relguard_figure_stops(guard, figure)) return RELGUARD_GOT_WORSE;
    if (relguard_smaller_total(figure) < needed_for(guard, figure)) return RELGUARD_TOO_FEW;
    return got_worse(guard, figure) ? RELGUARD_GOT_WORSE : RELGUARD_NOT_WORSE;
}

static const relguard_figure *first_with(const relguard *guard, relguard_fact fact) {
    for (uint32_t index = 0; index < guard->figure_count; index++) {
        if (fact_of(guard, &guard->figures[index]) == fact) return &guard->figures[index];
    }
    return NULL;
}

static relguard_judgement judgement_of(const relguard *guard, const relguard_figure *figure, relguard_fact fact) {
    relguard_judgement judgement = {.fact = fact};
    for (uint32_t index = 0; index < RELGUARD_NAME; index++) judgement.name[index] = figure->name[index];
    judgement.before = figure->sums[RELGUARD_OLD];
    judgement.now = figure->sums[RELGUARD_NEW];
    judgement.counted = relguard_smaller_total(figure);
    judgement.needed = needed_for(guard, figure);
    return judgement;
}

relguard_judgement relguard_judged(const relguard *guard) {
    const relguard_figure *worse = first_with(guard, RELGUARD_GOT_WORSE);
    const relguard_figure *thin = first_with(guard, RELGUARD_TOO_FEW);
    if (worse != NULL) return judgement_of(guard, worse, RELGUARD_GOT_WORSE);
    if (thin != NULL) return judgement_of(guard, thin, RELGUARD_TOO_FEW);
    if (guard->figure_count == 0 || guard->refused) return (relguard_judgement){.needed = guard->rule.judged_total};
    return (relguard_judgement){.fact = RELGUARD_NOT_WORSE};
}

bool relguard_counted(const relguard *guard, const char *name) {
    const relguard_figure *figure = relguard_find(guard, name);
    return figure != NULL && relguard_smaller_total(figure) >= figure->least_total;
}
