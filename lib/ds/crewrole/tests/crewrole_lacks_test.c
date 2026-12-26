#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/crewrole/crewrole.h"

enum { RUN = 41, SIZES = 7, PAPERS = 2, OTHERS = 5 };

static const crewrole_step g_step = {.seq = 12, .cluster = 3, .epoch = 2};

static crewrole_facts facts_of(const crewrole_handed *papers, uint32_t count) {
    return (crewrole_facts){.step = g_step, .run = RUN, .papers = papers, .paper_count = count, .screen = CREWROLE_SCREEN_NONE, .done = true};
}

static crewrole_handed paper_of(crewrole_paper kind) {
    return (crewrole_handed){.step = g_step, .run = RUN, .kind = kind};
}

static crewrole_variant sound_variant(uint32_t pages) {
    return (crewrole_variant){.pages = pages, .invented = pages, .checked = pages * SIZES};
}

static void draw(crewrole_facts *facts, uint32_t count) {
    facts->screen = CREWROLE_SCREEN_SHOWN;
    facts->sizes = SIZES;
    facts->variant_count = count;
    for (uint32_t index = 0; index < CREWROLE_VARIANTS_MOST; index++) facts->variants[index] = sound_variant(index + 1);
}

static void designer(ctest_t *test, const crewrole_facts *facts, uint32_t lacks) {
    CHECK_EQ_U64(test, crewrole_lacks(CREWROLE_DESIGNER, facts), lacks);
}

static void done_without_its_paper_is_not_done(ctest_t *test) {
    for (uint32_t job = 1; job <= CREWROLE_JOBS; job++) {
        crewrole_paper kind = crewrole_at((crewrole_job)job)->paper;
        crewrole_handed paper = paper_of(kind);
        crewrole_facts without = facts_of(NULL, 0);
        crewrole_facts with = facts_of(&paper, 1);
        uint32_t lacks = kind != CREWROLE_PAPER_NONE ? CREWROLE_LACKS_PAPER : CREWROLE_LACKS_NOTHING;
        CHECK_EQ_U64(test, crewrole_lacks((crewrole_job)job, &without), lacks);
        CHECK_EQ_U64(test, crewrole_lacks((crewrole_job)job, &with), CREWROLE_LACKS_NOTHING);
    }
}

static void a_paper_without_done_is_not_done(ctest_t *test) {
    for (uint32_t job = 1; job <= CREWROLE_JOBS; job++) {
        crewrole_handed paper = paper_of(crewrole_at((crewrole_job)job)->paper);
        crewrole_facts facts = facts_of(&paper, 1);
        facts.done = false;
        CHECK_EQ_U64(test, crewrole_lacks((crewrole_job)job, &facts), CREWROLE_LACKS_DONE);
    }
}

static void a_paper_of_another_run_step_or_kind_does_not_count(ctest_t *test) {
    crewrole_handed papers[OTHERS];
    for (uint32_t index = 0; index < OTHERS; index++) papers[index] = paper_of(CREWROLE_PAPER_FINDINGS);
    papers[0].run++;
    papers[1].step.seq++;
    papers[2].step.cluster++;
    papers[3].step.epoch++;
    papers[4].kind = CREWROLE_PAPER_REPORT;
    crewrole_facts facts = facts_of(papers, OTHERS);
    CHECK_EQ_U64(test, crewrole_lacks(CREWROLE_READER, &facts), CREWROLE_LACKS_PAPER);
    papers[4].kind = CREWROLE_PAPER_FINDINGS;
    CHECK_EQ_U64(test, crewrole_lacks(CREWROLE_READER, &facts), CREWROLE_LACKS_NOTHING);
}

static void an_unknown_run_or_step_has_no_paper(ctest_t *test) {
    crewrole_handed paper = paper_of(CREWROLE_PAPER_FINDINGS);
    crewrole_facts facts = facts_of(&paper, 1);
    paper.run = 0;
    facts.run = 0;
    CHECK_EQ_U64(test, crewrole_lacks(CREWROLE_READER, &facts), CREWROLE_LACKS_PAPER);
    paper = paper_of(CREWROLE_PAPER_FINDINGS);
    facts.run = RUN;
    paper.step.seq = 0;
    facts.step.seq = 0;
    CHECK_EQ_U64(test, crewrole_lacks(CREWROLE_READER, &facts), CREWROLE_LACKS_PAPER);
}

static void one_to_three_checked_variants_are_a_result(ctest_t *test) {
    const crewrole_handed papers[PAPERS] = {paper_of(CREWROLE_PAPER_DESIGN), paper_of(CREWROLE_PAPER_MOCKUP)};
    crewrole_facts facts = facts_of(papers, PAPERS);
    for (uint32_t count = 1; count <= CREWROLE_VARIANTS_MOST; count++) {
        draw(&facts, count);
        designer(test, &facts, CREWROLE_LACKS_NOTHING);
    }
    draw(&facts, CREWROLE_VARIANTS_MOST + 1);
    designer(test, &facts, CREWROLE_LACKS_FEWER_VARIANTS);
    facts.variant_count = UINT32_MAX;
    designer(test, &facts, CREWROLE_LACKS_FEWER_VARIANTS);
}

static void a_design_with_a_screen_without_pages_is_no_result(ctest_t *test) {
    const crewrole_handed papers[PAPERS] = {paper_of(CREWROLE_PAPER_DESIGN), paper_of(CREWROLE_PAPER_MOCKUP)};
    crewrole_facts facts = facts_of(papers, PAPERS);
    draw(&facts, 0);
    designer(test, &facts, CREWROLE_LACKS_PAGES);
    draw(&facts, 2);
    facts.variants[1] = sound_variant(0);
    designer(test, &facts, CREWROLE_LACKS_PAGES);
    draw(&facts, 1);
    facts.paper_count = 1;
    designer(test, &facts, CREWROLE_LACKS_PAGES);
    facts.papers = &papers[1];
    designer(test, &facts, CREWROLE_LACKS_PAPER);
}

static void every_page_is_checked_at_every_size(ctest_t *test) {
    const crewrole_handed papers[PAPERS] = {paper_of(CREWROLE_PAPER_DESIGN), paper_of(CREWROLE_PAPER_MOCKUP)};
    crewrole_facts facts = facts_of(papers, PAPERS);
    draw(&facts, CREWROLE_VARIANTS_MOST);
    facts.variants[2].checked = 0;
    designer(test, &facts, CREWROLE_LACKS_CHECK);
    facts.variants[2].checked = 3 * SIZES - 1;
    designer(test, &facts, CREWROLE_LACKS_CHECK);
    facts.variants[1].checked = 2 * SIZES + 1;
    facts.variants[2].checked = 3 * SIZES;
    designer(test, &facts, CREWROLE_LACKS_CHECK);
    draw(&facts, 1);
    facts.variants[0].checked = 0;
    facts.sizes = 0;
    designer(test, &facts, CREWROLE_LACKS_CHECK);
    facts.variants[0] = (crewrole_variant){.pages = 65536, .invented = 65536};
    facts.sizes = 65536;
    designer(test, &facts, CREWROLE_LACKS_CHECK);
}

static void an_open_finding_is_no_result(ctest_t *test) {
    const crewrole_handed papers[PAPERS] = {paper_of(CREWROLE_PAPER_DESIGN), paper_of(CREWROLE_PAPER_MOCKUP)};
    crewrole_facts facts = facts_of(papers, PAPERS);
    for (uint32_t index = 0; index < CREWROLE_VARIANTS_MOST; index++) {
        draw(&facts, CREWROLE_VARIANTS_MOST);
        facts.variants[index].open = 1;
        designer(test, &facts, CREWROLE_LACKS_REPAIR);
    }
}

static void every_page_has_invented_data(ctest_t *test) {
    const crewrole_handed papers[PAPERS] = {paper_of(CREWROLE_PAPER_DESIGN), paper_of(CREWROLE_PAPER_MOCKUP)};
    crewrole_facts facts = facts_of(papers, PAPERS);
    draw(&facts, CREWROLE_VARIANTS_MOST);
    facts.variants[2].invented = 2;
    designer(test, &facts, CREWROLE_LACKS_INVENTED_DATA);
}

static void only_a_designer_with_a_screen_needs_pages(ctest_t *test) {
    for (uint32_t job = 1; job <= CREWROLE_JOBS; job++) {
        crewrole_handed paper = paper_of(crewrole_at((crewrole_job)job)->paper);
        crewrole_facts facts = facts_of(&paper, 1);
        CHECK_EQ_U64(test, crewrole_lacks((crewrole_job)job, &facts), CREWROLE_LACKS_NOTHING);
        facts.screen = CREWROLE_SCREEN_SHOWN;
        CHECK_EQ_U64(test, crewrole_lacks((crewrole_job)job, &facts), job == CREWROLE_DESIGNER ? CREWROLE_LACKS_PAGES : CREWROLE_LACKS_NOTHING);
    }
}

static void an_unknown_screen_counts_as_a_screen(ctest_t *test) {
    crewrole_handed paper = paper_of(CREWROLE_PAPER_DESIGN);
    crewrole_facts facts = facts_of(&paper, 1);
    facts.screen = CREWROLE_SCREEN_UNKNOWN;
    designer(test, &facts, CREWROLE_LACKS_PAGES);
    facts.screen = (crewrole_screen)(CREWROLE_SCREEN_SHOWN + 1);
    designer(test, &facts, CREWROLE_LACKS_PAGES);
}

static void everything_that_is_missing_is_named_at_once(ctest_t *test) {
    crewrole_facts facts = {.variants = {{.pages = 2, .open = 1}}, .variant_count = 1};
    uint32_t drawings = CREWROLE_LACKS_PAGES | CREWROLE_LACKS_INVENTED_DATA | CREWROLE_LACKS_CHECK | CREWROLE_LACKS_REPAIR;
    designer(test, &facts, drawings | CREWROLE_LACKS_DONE | CREWROLE_LACKS_PAPER);
    facts.variant_count = CREWROLE_VARIANTS_MOST + 1;
    designer(test, &facts, drawings | CREWROLE_LACKS_FEWER_VARIANTS | CREWROLE_LACKS_DONE | CREWROLE_LACKS_PAPER);
}

static void what_is_no_job_is_never_done(ctest_t *test) {
    crewrole_facts facts = facts_of(NULL, 0);
    CHECK_EQ_U64(test, crewrole_lacks((crewrole_job)0, &facts), CREWROLE_LACKS_JOB);
    CHECK_EQ_U64(test, crewrole_lacks((crewrole_job)(CREWROLE_JOBS + 1), &facts), CREWROLE_LACKS_JOB);
    facts.done = false;
    CHECK_EQ_U64(test, crewrole_lacks((crewrole_job)0, &facts), CREWROLE_LACKS_JOB | CREWROLE_LACKS_DONE);
}

CTEST_SUITE("crewrole_lacks",
            {"done_without_its_paper_is_not_done", done_without_its_paper_is_not_done},
            {"a_paper_without_done_is_not_done", a_paper_without_done_is_not_done},
            {"a_paper_of_another_run_step_or_kind_does_not_count", a_paper_of_another_run_step_or_kind_does_not_count},
            {"an_unknown_run_or_step_has_no_paper", an_unknown_run_or_step_has_no_paper},
            {"one_to_three_checked_variants_are_a_result", one_to_three_checked_variants_are_a_result},
            {"a_design_with_a_screen_without_pages_is_no_result", a_design_with_a_screen_without_pages_is_no_result},
            {"every_page_is_checked_at_every_size", every_page_is_checked_at_every_size},
            {"an_open_finding_is_no_result", an_open_finding_is_no_result},
            {"every_page_has_invented_data", every_page_has_invented_data},
            {"only_a_designer_with_a_screen_needs_pages", only_a_designer_with_a_screen_needs_pages},
            {"an_unknown_screen_counts_as_a_screen", an_unknown_screen_counts_as_a_screen},
            {"everything_that_is_missing_is_named_at_once", everything_that_is_missing_is_named_at_once},
            {"what_is_no_job_is_never_done", what_is_no_job_is_never_done})
