#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/intake/tests/intake_kit.h"

enum { NEW_VERSION = 3, TOKENS = 7, RUNS_A_LOG = 16, VERSIONS = 2 };

typedef struct side {
    uint64_t wanted;
    bool agreed;
    bool fitted;
} side;

typedef struct world {
    ctest_t *test;
    side sides[VERSIONS];
    uint32_t word;
    uint32_t change;
    uint32_t now;
    bool on_the_way;
    bool red;
} world;

static bool next_order(uint32_t order[TOKENS]) {
    uint32_t place = TOKENS - 1;
    while (place > 0 && order[place - 1] >= order[place]) place--;
    if (place == 0) return false;
    uint32_t other = TOKENS - 1;
    while (order[other] <= order[place - 1]) other--;
    uint32_t kept = order[place - 1];
    order[place - 1] = order[other];
    order[other] = kept;
    for (uint32_t low = place, high = TOKENS - 1; low < high; low++, high--) {
        kept = order[low];
        order[low] = order[high];
        order[high] = kept;
    }
    return true;
}

static bool can_happen(const uint32_t order[TOKENS]) {
    for (uint32_t place = 0; place < TOKENS; place++) {
        if (order[place] == NEW_VERSION) return true;
        if (order[place] > NEW_VERSION) return false;
    }
    return false;
}

static uint32_t mark_of(const world *here, uint32_t version) {
    return here->word * VERSIONS + version;
}

static void push(world *here, uint32_t version) {
    landing_fit_wanted wanted;
    landing_answered answer = intake_kit_push(here->word, mark_of(here, version));
    landing_left left;
    bool replaced = intake_kit_out(INTAKE_BIND_LEFT, 0, &left, sizeof left);
    CHECK_EQ_U64(here->test, answer.result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(here->test, answer.version, version + 1);
    CHECK(here->test, version == 0 || answer.change == here->change);
    CHECK_EQ_U64(here->test, replaced, version == 1 && here->on_the_way);
    if (replaced) CHECK(here->test, left.why == LANDING_LEFT_NEW_VERSION && left.costs == 0 && left.version == 1);
    CHECK(here->test, intake_kit_out(INTAKE_BIND_FIT_WANTED, 0, &wanted, sizeof wanted));
    here->change = answer.change;
    here->now = version;
    here->on_the_way = true;
    here->sides[version].wanted = intake_find(intake_kit_book(), here->change)->trial.wanted;
}

static void say_yes(world *here, uint32_t version) {
    landing_agreed event = intake_kit_yes_of(here->change, INTAKE_KIT_READER);
    bool counts = here->on_the_way && here->now == version;
    event.version = version + 1;
    intake_kit_id(event.commit, mark_of(here, version));
    landing_answered answer = intake_kit_agree(&event);
    uint8_t why = version < here->now ? LANDING_REFUSED_OLD_VERSION : LANDING_REFUSED_NO_CHANGE;
    CHECK_EQ_U64(here->test, answer.result, counts ? LANDING_RESULT_TAKEN : LANDING_RESULT_REFUSED);
    CHECK_EQ_U64(here->test, answer.why, counts ? 0 : why);
    here->sides[version].agreed = counts;
}

static void say_fits(world *here, uint32_t version) {
    bool counts = here->on_the_way && here->now == version;
    intake_kit_fit trial = intake_kit_trial(here->change);
    trial.version = version + 1;
    trial.wanted = here->sides[version].wanted;
    CHECK(here->test, intake_kit_fitted(&trial));
    here->sides[version].fitted = counts;
}

static void say_built(world *here, uint32_t version) {
    landing_left event = {.change = here->change, .version = version + 1, .project = 1, .took_ms = 1, .usual_ms = 1,
                          .why = LANDING_LEFT_SLOW, .costs = 1, .id_bytes = 20};
    if (!here->red) {
        CHECK_EQ_U64(here->test, intake_kit_tick(1), EVTEST_OK);
        return;
    }
    CHECK_EQ_U64(here->test, intake_kit_step(INTAKE_BIND_LEFT, &event, sizeof event), EVTEST_OK);
    if (here->now == version) here->on_the_way = false;
}

static bool has_a_place(const world *here) {
    const side *now = &here->sides[here->now];
    return here->on_the_way && now->agreed && now->fitted;
}

static void take(world *here, uint32_t token) {
    bool before = has_a_place(here);
    uint32_t version = token > NEW_VERSION ? 1 : 0;
    uint32_t what = token > NEW_VERSION ? token - NEW_VERSION - 1 : token;
    if (token == NEW_VERSION) push(here, 1);
    else if (what == 0) say_yes(here, version);
    else if (what == 1) say_fits(here, version);
    else say_built(here, version);
    const intake_change *row = intake_find(intake_kit_book(), here->change);
    bool seated = row != NULL && row->seat != 0;
    bool joins = has_a_place(here) && !(before && token != NEW_VERSION);
    CHECK_EQ_U64(here->test, row != NULL, here->on_the_way);
    CHECK_EQ_U64(here->test, seated, has_a_place(here));
    CHECK_EQ_U64(here->test, intake_kit_count(INTAKE_BIND_JOINED), joins ? 1 : 0);
}

static void run(world *here, const uint32_t order[TOKENS]) {
    push(here, 0);
    for (uint32_t place = 0; place < TOKENS; place++) take(here, order[place]);
    if (here->on_the_way) CHECK_EQ_U64(here->test, intake_kit_wish(here->change, LANDING_WISH_OUT).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(here->test, intake_on_the_way(intake_kit_book()), 0);
}

static void all_orders(ctest_t *test, bool red) {
    uint32_t order[TOKENS] = {0, 1, 2, NEW_VERSION, 4, 5, 6};
    uint32_t runs = 0;
    do {
        if (!can_happen(order)) continue;
        if (runs % RUNS_A_LOG == 0) CHECK(test, intake_kit_open());
        world here = {.test = test, .word = runs % RUNS_A_LOG + 1, .red = red};
        run(&here, order);
        if (runs % RUNS_A_LOG == RUNS_A_LOG - 1) CHECK(test, intake_kit_folds_again());
        runs++;
    } while (next_order(order));
    CHECK_EQ_U64(test, runs, 1260);
}

static void t_all_orders_of_the_three_answers(ctest_t *test) {
    all_orders(test, false);
}

static void t_all_orders_when_the_build_sends_it_back(ctest_t *test) {
    all_orders(test, true);
}

CTEST_SUITE("intake_orders",
            {"all_orders_of_the_three_answers_with_a_new_version_between", t_all_orders_of_the_three_answers},
            {"all_orders_when_the_build_sends_it_back", t_all_orders_when_the_build_sends_it_back})
