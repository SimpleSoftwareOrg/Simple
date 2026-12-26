#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/crewrole/crewrole.h"

static bool same_step(const crewrole_step *left, const crewrole_step *right) {
    return left->seq == right->seq && left->cluster == right->cluster && left->epoch == right->epoch;
}

static bool handed_in(const crewrole_facts *facts, crewrole_paper kind) {
    if (facts->run == 0 || facts->step.seq == 0) return false;
    for (uint32_t index = 0; index < facts->paper_count; index++) {
        const crewrole_handed *paper = &facts->papers[index];
        if (paper->kind == kind && paper->run == facts->run && same_step(&paper->step, &facts->step)) return true;
    }
    return false;
}

static uint32_t variant_lacks(const crewrole_variant *variant, uint32_t sizes) {
    uint32_t lacks = CREWROLE_LACKS_NOTHING;
    if (variant->pages == 0) lacks |= CREWROLE_LACKS_PAGES;
    if (variant->invented != variant->pages) lacks |= CREWROLE_LACKS_INVENTED_DATA;
    if (sizes == 0 || variant->checked != (uint64_t)variant->pages * sizes) lacks |= CREWROLE_LACKS_CHECK;
    if (variant->open != 0) lacks |= CREWROLE_LACKS_REPAIR;
    return lacks;
}

static uint32_t drawings_lack(const crewrole_facts *facts) {
    uint32_t lacks = CREWROLE_LACKS_NOTHING;
    if (facts->variant_count == 0 || !handed_in(facts, CREWROLE_PAPER_MOCKUP)) lacks |= CREWROLE_LACKS_PAGES;
    if (facts->variant_count > CREWROLE_VARIANTS_MOST) lacks |= CREWROLE_LACKS_FEWER_VARIANTS;
    for (uint32_t index = 0; index < facts->variant_count && index < CREWROLE_VARIANTS_MOST; index++) {
        lacks |= variant_lacks(&facts->variants[index], facts->sizes);
    }
    return lacks;
}

uint32_t crewrole_lacks(crewrole_job job, const crewrole_facts *facts) {
    const crewrole_row *row = crewrole_at(job);
    uint32_t lacks = facts->done ? CREWROLE_LACKS_NOTHING : CREWROLE_LACKS_DONE;
    if (row == NULL) return lacks | CREWROLE_LACKS_JOB;
    if (row->paper != CREWROLE_PAPER_NONE && !handed_in(facts, row->paper)) lacks |= CREWROLE_LACKS_PAPER;
    if (job == CREWROLE_DESIGNER && facts->screen != CREWROLE_SCREEN_NONE) lacks |= drawings_lack(facts);
    return lacks;
}
