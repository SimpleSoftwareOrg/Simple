#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/crewrole/crewrole.h"

enum { PAPERS = 3, FEW = 3, KINDS = 7, JOBS = 11, FAULTS = 6 };

typedef struct fuzz_input {
    uint32_t job;
    uint32_t risk;
    uint32_t work;
    uint32_t faults;
    uint32_t screen;
    uint32_t count;
    uint32_t sizes;
    uint32_t done;
    uint32_t papers[PAPERS][FEW];
    uint32_t runs[FEW + 1];
    crewrole_variant variants[CREWROLE_VARIANTS_MOST];
} fuzz_input;

static fuzz_input g_input;
static crewrole_handed g_papers[PAPERS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static crewrole_job job_now(void) {
    return (crewrole_job)(g_input.job % JOBS);
}

static void check_rules(void) {
    static const crewrole_start starts[2][FAULTS] = {{1, 1, 2, 2, 2, 2}, {0, 0, 1, 2, 2, 2}};
    crewrole_job job = job_now();
    bool clerk = job == CREWROLE_CLERK;
    bool plain = clerk || (job == CREWROLE_CODER && g_input.risk == 1);
    bool first = (clerk || job == CREWROLE_CODER) && g_input.work == 1;
    uint32_t faults = g_input.faults < FAULTS ? g_input.faults : FAULTS - 1;
    bool known = job >= 1 && job <= CREWROLE_JOBS;
    require(crewrole_class(job, (crewrole_risk)g_input.risk) == (plain ? CREWROLE_PLAIN : CREWROLE_HARD));
    require(crewrole_rung(job, (crewrole_work)g_input.work, g_input.faults) == (known ? starts[first ? 1 : 0][faults] : CREWROLE_ASK_PERSON));
}

static void check_reading(void) {
    crewrole_run reader = {g_input.runs[0] % FEW, g_input.runs[1] % FEW};
    crewrole_run author = {g_input.runs[2] % FEW, g_input.runs[3] % FEW};
    bool apart = reader.number * author.number == 2 && reader.session * author.session == 2;
    require(crewrole_may_read(&reader, &author) == apart);
    require(crewrole_may_read(&author, &reader) == apart);
}

static bool holds_paper(uint32_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < PAPERS; index++) {
        const uint32_t *words = g_input.papers[index];
        found += words[0] % KINDS == kind && words[1] % FEW == 1 && words[2] % FEW == 1 ? 1u : 0u;
    }
    return found != 0;
}

static bool page_sound(const crewrole_variant *variant) {
    uint64_t wanted = 0;
    for (uint32_t size = 0; size < g_input.sizes; size++) wanted += variant->pages;
    return variant->pages != 0 && g_input.sizes != 0 && variant->invented == variant->pages && variant->checked == wanted && variant->open == 0;
}

static bool drawings_sound(void) {
    uint32_t sound = 0;
    for (uint32_t index = 0; index < CREWROLE_VARIANTS_MOST; index++) {
        sound += index < g_input.count && page_sound(&g_input.variants[index]) ? 1u : 0u;
    }
    return g_input.count != 0 && sound == g_input.count && holds_paper(CREWROLE_PAPER_MOCKUP);
}

static bool finished(crewrole_job job) {
    static const crewrole_paper papers[JOBS] = {0, 1, 2, 3, 0, 3, 4, 0, 0, 0, 0};
    bool known = job >= 1 && job <= CREWROLE_JOBS;
    bool handed = papers[job] == CREWROLE_PAPER_NONE || holds_paper(papers[job]);
    bool drawn = job != CREWROLE_DESIGNER || g_input.screen == 1 || drawings_sound();
    return known && handed && drawn && g_input.done % 2 == 1;
}

static void check_result(void) {
    crewrole_facts facts = {
        .step = {.seq = 1},
        .run = 1,
        .papers = g_papers,
        .paper_count = PAPERS,
        .screen = (crewrole_screen)g_input.screen,
        .variant_count = g_input.count,
        .sizes = g_input.sizes,
        .done = g_input.done % 2 == 1,
    };
    for (uint32_t index = 0; index < PAPERS; index++) {
        const uint32_t *words = g_input.papers[index];
        g_papers[index] = (crewrole_handed){.step = {.seq = words[2] % FEW}, .run = words[1] % FEW, .kind = (crewrole_paper)(words[0] % KINDS)};
    }
    memcpy(facts.variants, g_input.variants, sizeof facts.variants);
    require((crewrole_lacks(job_now(), &facts) == CREWROLE_LACKS_NOTHING) == finished(job_now()));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    g_input.sizes %= KINDS + 1;
    require((crewrole_at((crewrole_job)g_input.job) != NULL) == (g_input.job >= 1 && g_input.job <= CREWROLE_JOBS));
    check_rules();
    check_reading();
    check_result();
    return 0;
}
