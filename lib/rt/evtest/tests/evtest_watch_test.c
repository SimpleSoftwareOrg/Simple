#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/wide.h"

enum { USED_PAGE = 3, FIRST_FRESH = 8, SPOTS = 3, VALUE = 0x5A, HAND = 0, PAIR_AT = 41, STEPS = 20 };

static evtest_kit kit;
static uint32_t fresh_page;

static unsigned char *byte_at(uint32_t place, uint32_t offset) {
    return &evtest_wide_states[place].bytes[offset];
}

static uint32_t spot_in(uint32_t page, uint32_t spot) {
    static const uint32_t into[SPOTS] = {0, 1777, WIDE_PAGE - 1};
    return page * WIDE_PAGE + into[spot];
}

static bool named_by_kit(evtest_rc result, uint64_t seq) {
    evtest_refusal_info refusal = evtest_kit_refusal(&kit);
    if (result != EVTEST_REFUSED || refusal.reason != EV_REFUSED_STATE_CHANGED) return false;
    if (refusal.instance != HAND || refusal.kind != WIDE_GO || refusal.at_seq != seq) return false;
    return refusal.module != NULL && strcmp(refusal.module, "wide.hand") == 0;
}

static bool kit_names(uint32_t act, uint32_t place, uint32_t offset) {
    wide_order order = {.act = act, .place = place, .offset = offset, .value = VALUE};
    uint64_t seq = evtest_next_seq(&kit.bench);
    if (!named_by_kit(evtest_wide_step(&kit, &order), seq)) return false;
    if (act != WIDE_BY_HANDLER) return true;
    if (*byte_at(place, offset) != 0) return false;
    seq = evtest_next_seq(&kit.bench);
    return named_by_kit(evtest_wide_deliver(&kit, &order), seq);
}

static bool pair_names(uint32_t act, uint32_t place, uint32_t offset) {
    wide_order order = {.act = act, .place = place, .offset = offset, .value = VALUE};
    evstep_result result;
    evstep_rc stepped = evtest_wide_pair_step(&order, true, &result);
    if (*byte_at(place, offset) != VALUE) return false;
    *byte_at(place, offset) = 0;
    if (stepped != EVSTEP_REFUSED || result.reason != EV_REFUSED_STATE_CHANGED) return false;
    return result.instance == HAND && result.kind == WIDE_GO && result.at_seq == PAIR_AT;
}

typedef bool (*names_fn)(uint32_t act, uint32_t place, uint32_t offset);

static uint32_t missed_in(names_fn names, uint32_t act, uint32_t place, bool knows) {
    uint32_t missed = 0;
    for (uint32_t spot = 0; spot < SPOTS; spot++) {
        uint32_t fresh = spot_in(FIRST_FRESH + fresh_page, spot);
        fresh_page += 2;
        if (!names(act, place, spot_in(USED_PAGE, spot))) missed++;
        if (knows && !evtest_wide_unused(byte_at(place, fresh))) missed++;
        if (!names(act, place, fresh)) missed++;
    }
    if (!names(act, place, WIDE_BYTES - 1)) missed++;
    if (!names(act, place, WIDE_KEPT_BYTES)) missed++;
    return missed;
}

static void use_pages(void) {
    for (uint32_t place = 0; place < WIDE_STATES; place++) *byte_at(place, USED_PAGE * WIDE_PAGE + 99) = 1;
}

static bool open_used(void) {
    wide_order rest = {.act = WIDE_REST, .place = WIDE_OWN, .offset = 0, .value = 0};
    if (!evtest_wide_open(&kit)) return false;
    use_pages();
    return evtest_wide_step(&kit, &rest) == EVTEST_OK;
}

static void t_a_wrong_write_is_named(ctest_t *test) {
    bool knows = evtest_wide_knows();
    CHECK(test, open_used());
    for (uint32_t place = WIDE_OWN; place <= WIDE_NEAR; place++) {
        CHECK_EQ_U64(test, missed_in(kit_names, WIDE_BY_HANDLER, place, knows), 0);
        CHECK_EQ_U64(test, missed_in(kit_names, WIDE_BY_FOLD, place, knows), 0);
    }
    CHECK(test, !evtest_kit_spoiled(&kit));
}

static void t_a_wrong_write_into_another_system_is_named(ctest_t *test) {
    bool knows = evtest_wide_knows();
    CHECK(test, evtest_wide_pair_open());
    use_pages();
    CHECK(test, pair_names(WIDE_BY_HANDLER, WIDE_OWN, WIDE_PAGE));
    for (uint32_t place = WIDE_OWN; place < WIDE_STATES; place++) {
        CHECK_EQ_U64(test, missed_in(pair_names, WIDE_BY_HANDLER, place, knows), 0);
        CHECK_EQ_U64(test, missed_in(pair_names, WIDE_BY_FOLD, place, knows), 0);
    }
}

static evtest_rc act_on(uint32_t act, uint32_t offset, uint32_t value) {
    wide_order order = {.act = act, .place = WIDE_NEAR, .offset = offset, .value = value};
    return evtest_wide_step(&kit, &order);
}

static void t_a_write_that_puts_back_zero_changes_nothing(ctest_t *test) {
    bool knows = evtest_wide_knows();
    uint32_t written = 150 * WIDE_PAGE + 5;
    uint32_t undone = 200 * WIDE_PAGE + 5;
    CHECK(test, open_used());
    CHECK_EQ_I64(test, act_on(WIDE_BY_HANDLER, written, 0), EVTEST_OK);
    CHECK_EQ_I64(test, act_on(WIDE_BY_FOLD, written + WIDE_PAGE, 0), EVTEST_OK);
    CHECK_EQ_I64(test, act_on(WIDE_AND_BACK, undone, VALUE), EVTEST_OK);
    CHECK(test, !knows || !evtest_wide_unused(byte_at(WIDE_NEAR, undone)));
    *byte_at(WIDE_NEAR, undone) = VALUE;
    CHECK_EQ_I64(test, act_on(WIDE_REST, 0, 0), EVTEST_OK);
    CHECK_EQ_I64(test, act_on(WIDE_BY_HANDLER, undone, 0), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_STATE_CHANGED);
}

static void t_a_page_that_becomes_used_is_read_from_then_on(ctest_t *test) {
    bool knows = evtest_wide_knows();
    uint32_t page = 250 * WIDE_PAGE;
    CHECK(test, open_used());
    CHECK(test, !knows || evtest_wide_unused(byte_at(WIDE_NEAR, page)));
    *byte_at(WIDE_NEAR, page + 9) = 1;
    CHECK(test, !evtest_wide_unused(byte_at(WIDE_NEAR, page)));
    for (uint32_t step = 0; step < STEPS; step++) {
        *byte_at(WIDE_NEAR, page + 9) = 1;
        CHECK_EQ_I64(test, act_on(WIDE_REST, 0, 0), EVTEST_OK);
        CHECK_EQ_I64(test, act_on(WIDE_BY_HANDLER, page + 9, 2), EVTEST_REFUSED);
        *byte_at(WIDE_NEAR, page + 9) = 1;
        CHECK_EQ_I64(test, act_on(WIDE_BY_FOLD, page + 10 + step, 2), EVTEST_REFUSED);
    }
}

CTEST_SUITE("evtest_watch", {"a_wrong_write_is_named", t_a_wrong_write_is_named},
            {"a_wrong_write_into_another_system_is_named", t_a_wrong_write_into_another_system_is_named},
            {"a_write_that_puts_back_zero_changes_nothing", t_a_write_that_puts_back_zero_changes_nothing},
            {"a_page_that_becomes_used_is_read_from_then_on", t_a_page_that_becomes_used_is_read_from_then_on})
