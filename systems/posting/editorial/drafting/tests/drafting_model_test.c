#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/shared/posting_event_times/tests/posting_history_kit.h"

enum { DRAFTING_MODEL_SEEDS = 30, DRAFTING_MODEL_FACTS = 1500 };

static drafting_state drafting_model_state;

static void drafting_model_check_text(ctest_t *test, const char *held, uint64_t len, uint32_t stamp) {
    char text[HISTORY_KIT_STAMP_BYTES] = {0};
    if (stamp != 0) history_kit_text(text, stamp);
    CHECK_EQ_U64(test, len, stamp != 0 ? 8 : 0);
    CHECK_EQ_MEM(test, held, 8, text, 8);
}

static void drafting_model_check_rows(ctest_t *test, const drafting_event *held, uint32_t event) {
    uint32_t core = history_kit_stamp(event, POSTING_EVENT_CORE);
    uint32_t tickets = history_kit_stamp(event, POSTING_EVENT_TICKETS);
    uint32_t images = history_kit_stamp(event, POSTING_EVENT_IMAGES);
    char text[HISTORY_KIT_STAMP_BYTES];
    CHECK_EQ_U64(test, held->has_core, core != 0);
    CHECK_EQ_I64(test, held->core.start_utc, core != 0 ? history_kit_start_utc(core) : 0);
    CHECK_EQ_U64(test, held->has_tickets, tickets != 0);
    CHECK_EQ_U64(test, held->tickets_count + held->tickets_cut, tickets != 0 ? 2 : 0);
    CHECK_EQ_I64(test, held->tickets[0].price, tickets);
    CHECK_EQ_U64(test, held->has_images, images != 0);
    CHECK_EQ_U64(test, held->images_count + held->images_cut, images != 0 ? 2 : 0);
    history_kit_text(text, images);
    if (images != 0) CHECK_EQ_MEM(test, held->images[0].url + 24, 8, text, 8);
}

static uint32_t drafting_model_known(uint32_t event) {
    uint32_t known = history_kit_stamp(event, POSTING_EVENT_CORE) | history_kit_stamp(event, POSTING_EVENT_NAME);
    known |= history_kit_stamp(event, POSTING_EVENT_SLUG) | history_kit_stamp(event, POSTING_EVENT_CONTENT);
    return known | history_kit_stamp(event, POSTING_EVENT_TICKETS) | history_kit_stamp(event, POSTING_EVENT_IMAGES);
}

static uint32_t drafting_model_check(ctest_t *test, uint32_t event) {
    uint32_t content = history_kit_stamp(event, POSTING_EVENT_CONTENT);
    uint8_t event_id[16];
    const drafting_event *held;
    history_kit_id(event_id, event);
    held = drafting_event_find(&drafting_model_state, event_id);
    CHECK_EQ_U64(test, held != NULL, drafting_model_known(event) != 0);
    if (held == NULL) return 0;
    drafting_model_check_text(test, held->name, held->name_len, history_kit_stamp(event, POSTING_EVENT_NAME));
    drafting_model_check_text(test, held->slug, held->slug_len, history_kit_stamp(event, POSTING_EVENT_SLUG));
    drafting_model_check_text(test, held->djs, held->djs_bytes, content);
    CHECK_EQ_U64(test, held->has_content, content != 0);
    CHECK_EQ_U64(test, held->cut_fields, content != 0 && content % 2u == 0);
    drafting_model_check_rows(test, held, event);
    return 1;
}

static void t_random_facts_end_as_the_highest_number_model(ctest_t *test) {
    for (uint64_t seed = 1; seed <= DRAFTING_MODEL_SEEDS; seed++) {
        uint32_t held = 0;
        drafting_init(&drafting_model_state);
        history_kit_start(seed);
        for (uint32_t count = 0; count < DRAFTING_MODEL_FACTS; count++) {
            const history_kit_fact *fact = history_kit_next();
            CHECK(test, drafting_fold(&drafting_model_state, &fact->head, fact->payload));
        }
        for (uint32_t event = 0; event < HISTORY_KIT_EVENTS; event++) held += drafting_model_check(test, event);
        CHECK_EQ_U64(test, drafting_model_state.event_count, held);
    }
}

CTEST_SUITE("drafting_model",
            {"random_facts_end_as_the_highest_number_model", t_random_facts_end_as_the_highest_number_model})
