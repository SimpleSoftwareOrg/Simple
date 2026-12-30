#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_content/tests/posting_content_alone.h"

#include "drafting_audit_fuzz_cases.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_MAX_STORED = 8, FUZZ_MAX_STEPS = 5, FUZZ_STEP_BYTES = 32 };

static _Alignas(8) unsigned char fuzz_area[262144];
static drafting_state fuzz_state;
static rules_state fuzz_rules_state;
static posts_state fuzz_posts_state;
static posting_content_state fuzz_content_state;
static drafting_scratch fuzz_scratch;
static evtest fuzz_bench;
static draft_form_room fuzz_room;
static draft_form_draft fuzz_draft;
static bool fuzz_opened;

static const ev_selector fuzz_rules_sel[] = {{.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_selector fuzz_posts_sel[] = {{.name = "editorial.posts", .bytes = sizeof(posts_state)}};
static const ev_module fuzz_rules_mod = {
    .name = "editorial.rules", .selectors = fuzz_rules_sel, .selector_count = 1, .state_bytes = sizeof(rules_state)};
static const ev_module fuzz_posts_mod = {
    .name = "editorial.posts", .selectors = fuzz_posts_sel, .selector_count = 1, .state_bytes = sizeof(posts_state)};

static const ev_instance fuzz_instances[] = {
    {.module = &drafting_module, .state = &fuzz_state, .state_bytes = sizeof fuzz_state},
    {.module = &fuzz_rules_mod, .state = &fuzz_rules_state, .state_bytes = sizeof fuzz_rules_state},
    {.module = &fuzz_posts_mod, .state = &fuzz_posts_state, .state_bytes = sizeof fuzz_posts_state},
};

static const ev_instance fuzz_shared[] = {
    {.module = &posting_content_alone, .state = &fuzz_content_state, .state_bytes = sizeof fuzz_content_state},
};

static const ev_subsystem fuzz_subsystem = {
    .name = "editorial", .catalog = &editorial_catalog, .instances = fuzz_instances, .instance_count = 3,
};

static void drafting_audit_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void drafting_audit_fuzz_open(void) {
    evtest_config config = {
        .system_name = "posting", .subsystem = &fuzz_subsystem, .foreign = &posting_foreign,
        .shared = fuzz_shared, .shared_count = 1,
        .module = "editorial.drafting", .area = fuzz_area, .area_bytes = sizeof fuzz_area,
        .scratch = &fuzz_scratch, .scratch_bytes = sizeof fuzz_scratch, .system_number = 7};
    if (!fuzz_opened) {
        posting_content_alone_open();
        drafting_audit_fuzz_require(evtest_open(&fuzz_bench, &config, NULL) == EVTEST_OK);
        fuzz_opened = true;
    }
    memset(&fuzz_content_state, 0, sizeof fuzz_content_state);
    drafting_init(&fuzz_state);
}

static void drafting_audit_fuzz_check(void) {
    const draft_form_aim aim = {.channel = 1u, .lang = {'e', 'n'}};
    const draft_form_aim placed = {.content = &fuzz_content_state, .channel = 1u, .lang = {'e', 'n'}};
    uint16_t window = drafting_window_days(&fuzz_state);
    drafting_audit_fuzz_require(window >= 1u && window <= 365u);
    drafting_audit_fuzz_require(fuzz_state.event_count <= DRAFTING_EVENTS_CAP);
    drafting_audit_fuzz_require(fuzz_state.post_count <= DRAFTING_POSTS_CAP);
    drafting_audit_fuzz_require(fuzz_state.pub_count <= DRAFTING_PUBS_CAP);
    drafting_audit_fuzz_require(fuzz_state.route_count <= DRAFTING_ROUTES_CAP);
    (void)drafting_waiting_count(&fuzz_state);
    (void)drafting_live_changed_count(&fuzz_state, &fuzz_content_state);
    (void)drafting_attention_count(&fuzz_state);
    for (size_t index = 0; index < DRAFTING_EVENTS_CAP; index++) {
        if (fuzz_state.events[index].used == 0) continue;
        drafting_audit_fuzz_require(drafting_build(&fuzz_state.events[index], aim, &fuzz_room, &fuzz_draft) == DRAFT_FORM_READY);
        drafting_audit_fuzz_require(fuzz_draft.text_bytes <= EDITORIAL_TEXT_MAX && fuzz_draft.image_count <= 4u);
        (void)drafting_build(&fuzz_state.events[index], placed, &fuzz_room, &fuzz_draft);
        drafting_audit_fuzz_require(fuzz_draft.text_bytes <= EDITORIAL_TEXT_MAX && fuzz_draft.image_count <= 4u);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t stored_count = size == 0 ? 0 : data[0] % (FUZZ_MAX_STORED + 1u);
    size_t step_count = size < 2 ? 0 : data[1] % (FUZZ_MAX_STEPS + 1u);
    size_t offset = 2;
    drafting_audit_fuzz_open();
    for (size_t index = 0; index < stored_count && offset + FUZZ_STEP_BYTES <= size; index++) {
        drafting_audit_fuzz_fold_case(data + offset, &fuzz_state, &fuzz_bench);
        offset += FUZZ_STEP_BYTES;
    }
    drafting_audit_fuzz_check();
    for (size_t index = 0; index < step_count && offset + FUZZ_STEP_BYTES <= size; index++) {
        drafting_audit_fuzz_step_case(data + offset, &fuzz_bench);
        offset += FUZZ_STEP_BYTES;
    }
    drafting_audit_fuzz_check();
    return 0;
}
