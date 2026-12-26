#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/goodline/goodline.h"

enum { RECORD = 4, FACTS = 1024, KINDS = 12, CHECKS = 20, REDS = 20, NEAR = 24, OWED_ONE_IN = 7, LIMIT = 64, SECONDS = 600, FEW = 4, HALF = 128 };
enum { FAR_JUMP = 300, LONG_WAY = 280 };

typedef struct goodline_step {
    goodline_fact fact;
    goodline_red reds[REDS];
} goodline_step;

static goodline g_line;
static goodline g_before;
static goodline g_again;
static goodline g_right;
static goodline_step g_steps[FACTS];
static uint32_t g_accepted;
static uint32_t g_landed[FACTS + 1];
static uint32_t g_landed_count;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t near_landing(uint32_t pick) {
    if (pick % FEW == 0) return g_line.good;
    if (pick % FEW == 1) return g_line.last_built;
    return g_line.newest + 1u - pick % NEAR;
}

static uint32_t build_landing(goodline_kind kind, uint32_t pick) {
    if (pick % NEAR == 0) return near_landing(pick / NEAR);
    if (kind == GOODLINE_LANDED) return g_line.newest + 1u;
    if (kind == GOODLINE_BUILD_STARTED) return pick % FEW == 0 ? near_landing(pick / FEW) : goodline_next_build(&g_line);
    return g_line.building;
}

static uint32_t mark_landing(const goodline_mark *mark, uint32_t pick) {
    if (pick % FEW == 0) return mark->asked;
    if (pick % FEW == 1) return g_line.last_built;
    if (pick % FEW == 2) return g_line.newest;
    return mark->older + pick % (GOODLINE_STEPS + 2u);
}

static void fill_red(goodline_fact *fact, const uint8_t *data) {
    const goodline_mark *mark = &g_line.marks[data[1] % GOODLINE_MARKS];
    fact->check = mark->state == GOODLINE_FREE ? data[1] % CHECKS : mark->check;
    fact->landing = mark_landing(mark, data[2]);
    fact->since = data[3] % FEW == 0 ? mark->older + data[3] / FEW % GOODLINE_STEPS : 0;
    fact->green_alone = data[3] % OWED_ONE_IN != 0;
}

static uint32_t hand_number(const goodline_fact *fact, uint32_t pick) {
    if (fact->kind == GOODLINE_LATEST_MOVED) return g_line.newest + (pick % FEW == 0 ? pick * FEW % FAR_JUMP : pick % FEW);
    if (pick % NEAR == 0) return pick % HALF == 0 ? g_line.newest + 1u : 0;
    if (pick % NEAR == 1) return g_line.newest > LONG_WAY + pick ? g_line.newest - LONG_WAY - pick : 0;
    return g_line.newest > pick % NEAR ? g_line.newest - pick % NEAR : g_line.newest;
}

static void fill_hand(goodline_fact *fact, uint32_t pick) {
    const goodline_landing *row = 0;
    fact->landing = hand_number(fact, pick);
    row = goodline_find(&g_line, fact->landing);
    if (fact->repair && row != 0) memcpy(fact->tree, row->tree, sizeof fact->tree);
}

static void fill(goodline_step *step, const uint8_t *data) {
    goodline_fact *fact = &step->fact;
    uint32_t mix = data[3];
    memset(step, 0, sizeof *step);
    fact->kind = (goodline_kind)(data[0] % KINDS);
    fact->time_s = data[2];
    fact->tree[0] = data[2];
    fact->tree[GOODLINE_TREE_BYTES - 1] = data[3];
    fact->repair = data[3] % FEW == 0;
    fact->red_count = data[2] < HALF ? data[2] % FEW : data[2] % (REDS + 1u);
    for (uint32_t index = 0; index < REDS; index++) {
        step->reds[index] = (goodline_red){(mix * (index + 1u) + index) % CHECKS, (mix + index) % OWED_ONE_IN == 0};
    }
    fact->landing = build_landing(fact->kind, data[1]);
    if (fact->kind == GOODLINE_WITHDRAWN) fact->landing = near_landing(data[1]);
    if (fact->kind == GOODLINE_CHECK_MARKED || fact->kind == GOODLINE_MARK_GONE || fact->kind == GOODLINE_RED_CLEARED) fill_red(fact, data);
    if (fact->kind == GOODLINE_LATEST_MOVED || fact->kind == GOODLINE_GOOD_MOVED) fill_hand(fact, data[1]);
}

static goodline_rc apply(goodline *line, const goodline_step *step) {
    goodline_fact fact = step->fact;
    fact.reds = step->reds;
    return goodline_apply(line, &fact);
}

static uint32_t answer_of(uint32_t landing) {
    for (uint32_t index = g_accepted; index > 0; index--) {
        const goodline_fact *fact = &g_steps[index - 1u].fact;
        if (fact->landing != landing) continue;
        if (fact->kind == GOODLINE_WITHDRAWN) return FACTS;
        if (fact->kind == GOODLINE_BUILD_ENDED) return index - 1u;
    }
    return FACTS;
}

static bool excused(uint32_t answer, uint32_t check) {
    for (uint32_t index = answer + 1u; index < g_accepted; index++) {
        const goodline_fact *fact = &g_steps[index].fact;
        if (fact->check != check || fact->landing != g_steps[answer].fact.landing) continue;
        if (fact->kind == GOODLINE_MARK_GONE || (fact->kind == GOODLINE_RED_CLEARED && fact->since == 0)) return true;
    }
    return false;
}

static uint32_t landings_up_to(uint32_t number) {
    uint32_t count = 0;
    while (count < g_landed_count && g_landed[count] <= number) count++;
    return count;
}

static bool is_landing(uint32_t number) {
    uint32_t count = landings_up_to(number);
    return count != 0 && g_landed[count - 1u] == number;
}

static const goodline_fact *last_hand(uint32_t number, const uint8_t *tree) {
    for (uint32_t index = g_accepted; index > 0; index--) {
        const goodline_fact *fact = &g_steps[index - 1u].fact;
        if (fact->kind != GOODLINE_GOOD_MOVED || fact->landing != number) continue;
        if (memcmp(fact->tree, tree, sizeof fact->tree) == 0) return fact;
    }
    return 0;
}

static void check_moved(void) {
    uint32_t answer = answer_of(g_line.good);
    require(g_line.good > g_before.good && g_line.doubted == 0 && answer != FACTS && g_line.stands == GOODLINE_GOOD_BY_BUILD);
    require(memcmp(g_line.good_tree, goodline_find(&g_line, g_line.good)->tree, sizeof g_line.good_tree) == 0);
    for (uint32_t index = 0; index < g_steps[answer].fact.red_count; index++) {
        const goodline_red *red = &g_steps[answer].reds[index];
        require(!red->owed && excused(answer, red->check));
    }
}

static void check_good(const goodline_fact *fact) {
    if (fact->kind == GOODLINE_GOOD_MOVED) {
        require(g_line.good == fact->landing && g_line.doubted == 0 && g_line.stands == GOODLINE_GOOD_BY_HAND);
        require(memcmp(g_line.good_tree, fact->tree, sizeof fact->tree) == 0);
        return;
    }
    if (g_line.good != g_before.good) check_moved();
    else require(g_line.stands == g_before.stands && memcmp(g_line.good_tree, g_before.good_tree, sizeof g_line.good_tree) == 0);
}

static bool takes_answer_of_good(const goodline_fact *fact) {
    const goodline_landing *row = goodline_find(&g_line, fact->landing);
    if (fact->kind != GOODLINE_WITHDRAWN || fact->landing != g_before.good) return false;
    return row == 0 || memcmp(row->tree, g_before.good_tree, sizeof row->tree) == 0;
}

static bool began_after_the_doubt(uint32_t landing) {
    for (uint32_t index = g_accepted; index > 0; index--) {
        const goodline_fact *fact = &g_steps[index - 1u].fact;
        if (fact->kind == GOODLINE_BUILD_STARTED && fact->landing == landing) return true;
        if (fact->kind == GOODLINE_WITHDRAWN && fact->landing == g_before.good) return false;
    }
    return false;
}

static void check_doubt(const goodline_fact *fact) {
    bool began = takes_answer_of_good(fact);
    if (fact->kind == GOODLINE_GOOD_MOVED) return;
    if (began) require(g_line.doubted != 0);
    if (!began && g_before.doubted == 0) require(g_line.doubted == 0);
    if (g_before.doubted != 0 && g_line.doubted == 0) require(fact->landing >= g_before.good && began_after_the_doubt(fact->landing));
}

static bool is_red_on(const goodline_mark *mark, uint32_t landing) {
    const goodline_landing *row = goodline_find(&g_line, landing);
    return row != 0 && (row->red_marks >> (mark - g_line.marks) & 1u) != 0;
}

static bool is_far_step(const goodline_mark *mark) {
    uint32_t before = landings_up_to(mark->older);
    if (!is_landing(mark->older)) return false;
    if (landings_up_to(mark->asked) - before >= GOODLINE_STRIDE) return true;
    return before < 2 || goodline_find(&g_line, g_landed[before - 2u]) == 0;
}

static const goodline_span *span_of(const goodline_mark *mark) {
    return &g_line.spans[mark - g_line.marks];
}

static bool begins_by_hand(const goodline_mark *mark) {
    const goodline_landing *row = goodline_find(&g_line, mark->older);
    if (row != 0 && memcmp(row->tree, span_of(mark)->older_tree, sizeof row->tree) == 0) return false;
    return last_hand(mark->older, span_of(mark)->older_tree) != 0;
}

static bool begins_at_landing(const goodline_mark *mark) {
    const goodline_landing *row = goodline_find(&g_line, mark->older);
    if (row == 0) return is_landing(mark->older);
    return memcmp(row->tree, span_of(mark)->older_tree, sizeof row->tree) == 0;
}

static void check_steps(const goodline_span *span) {
    uint32_t first = landings_up_to(span->landings[0]);
    for (uint32_t index = 1; index < span->count; index++) require(span->landings[index] == g_landed[first + index - 1u]);
}

static void check_green_step(const goodline_mark *mark) {
    if (goodline_find(&g_line, mark->green) == 0 || mark->green <= mark->older) return;
    require(landings_up_to(mark->asked) - landings_up_to(mark->green) > GOODLINE_STRIDE);
}

static void check_span(const goodline_mark *mark) {
    goodline_span span = goodline_span_of(&g_line, mark->check);
    if (mark->state != GOODLINE_ASKED) {
        require(span.count == 0);
        return;
    }
    require(span.count >= 1 && span.count <= GOODLINE_STEPS && span.landings[span.count - 1u] == mark->asked);
    require(span.landings[0] == mark->older && (begins_at_landing(mark) || begins_by_hand(mark)));
    require(mark->older == mark->asked || !is_red_on(mark, mark->older) || is_far_step(mark) || begins_by_hand(mark));
    require(goodline_find(&g_line, mark->asked) == 0 || is_red_on(mark, mark->asked));
    check_steps(&span);
    check_green_step(mark);
}

static bool was_green(uint32_t landing, uint32_t check) {
    uint32_t answer = answer_of(landing);
    if (answer == FACTS) return false;
    for (uint32_t index = 0; index < g_steps[answer].fact.red_count; index++) {
        const goodline_red *red = &g_steps[answer].reds[index];
        if (red->check == check && (red->owed || !excused(answer, check))) return false;
    }
    return true;
}

static bool went_there(uint32_t landing, uint32_t check) {
    for (uint32_t index = 0; index < g_accepted; index++) {
        const goodline_fact *fact = &g_steps[index].fact;
        if (fact->kind == GOODLINE_MARK_GONE && fact->landing == landing && fact->check == check) return true;
    }
    return false;
}

static bool was_unsteady(uint32_t check) {
    for (uint32_t index = 0; index < g_accepted; index++) {
        const goodline_fact *fact = &g_steps[index].fact;
        if (fact->kind == GOODLINE_RED_CLEARED && fact->since != 0 && fact->check == check) return true;
    }
    return false;
}

static bool is_hand_good(uint32_t number) {
    return g_line.stands == GOODLINE_GOOD_BY_HAND && g_line.good == number && g_line.doubted == 0;
}

static bool is_new_question(uint32_t index) {
    const goodline_mark *mark = &g_line.marks[index];
    const goodline_mark *before = &g_before.marks[index];
    if (mark->state != GOODLINE_ASKED) return false;
    if (before->state != GOODLINE_ASKED || before->asked != mark->asked) return true;
    return memcmp(&g_before.spans[index], &g_line.spans[index], sizeof g_line.spans[index]) != 0;
}

static void check_question(const goodline_mark *mark) {
    if (was_unsteady(mark->check)) return;
    for (uint32_t step = 1; step + 1u < span_of(mark)->count; step++) {
        uint32_t landing = span_of(mark)->landings[step];
        require(goodline_find(&g_line, landing) == 0 || !was_green(landing, mark->check));
    }
    if (mark->older == mark->asked || is_far_step(mark) || begins_by_hand(mark)) return;
    require(is_hand_good(mark->older) || was_green(mark->older, mark->check) || went_there(mark->older, mark->check));
}

static bool was_forgotten_later(uint32_t index) {
    return goodline_find(&g_line, g_line.good) == 0 && g_before.good == g_line.good && !is_new_question(index);
}

static void check_good_step(const goodline_mark *mark) {
    const goodline_landing *row = goodline_find(&g_line, g_line.good);
    uint32_t after = landings_up_to(g_line.good);
    if (mark->state != GOODLINE_ASKED || !is_hand_good(g_line.good)) return;
    if (was_forgotten_later((uint32_t)(mark - g_line.marks))) return;
    if (row != 0 && memcmp(row->tree, g_line.good_tree, sizeof row->tree) == 0) return;
    require(mark->asked > g_line.good);
    if (landings_up_to(mark->asked) - after > GOODLINE_STRIDE || goodline_find(&g_line, g_landed[after]) == 0) return;
    require(mark->older >= g_line.good);
}

static void check_marks(void) {
    for (uint32_t index = 0; index < GOODLINE_MARKS; index++) {
        const goodline_mark *mark = &g_line.marks[index];
        if (mark->state == GOODLINE_FREE) continue;
        check_span(mark);
        if (is_new_question(index)) check_question(mark);
        check_good_step(mark);
        require(mark->fault == 0 || (mark->state == GOODLINE_MARKED && mark->fault > mark->older && mark->fault <= mark->asked && is_landing(mark->fault)));
        for (uint32_t other = 0; other < index; other++) {
            require(g_line.marks[other].state == GOODLINE_FREE || g_line.marks[other].check != mark->check);
        }
    }
}

static void check_next(void) {
    uint32_t next = goodline_next_build(&g_line);
    uint32_t base = landings_up_to(g_line.last_built > g_line.good ? g_line.last_built : g_line.good);
    goodline_fact start = {.kind = GOODLINE_BUILD_STARTED, .landing = next};
    if (next == 0) return;
    require(g_line.building == 0 && goodline_find(&g_line, next) != 0 && is_landing(next));
    if ((g_line.last_built != 0 || g_line.stands != GOODLINE_NO_GOOD) && landings_up_to(next) > base + GOODLINE_STRIDE) {
        require(goodline_find(&g_line, g_landed[landings_up_to(next) - 2u]) == 0);
    }
    memcpy(&g_again, &g_line, sizeof g_again);
    require(goodline_apply(&g_again, &start) == GOODLINE_APPLIED);
}

static bool is_owed_on(uint32_t landing, uint32_t check) {
    uint32_t answer = answer_of(landing);
    if (answer == FACTS) return false;
    for (uint32_t index = 0; index < g_steps[answer].fact.red_count; index++) {
        if (g_steps[answer].reds[index].check == check && g_steps[answer].reds[index].owed) return true;
    }
    return false;
}

static bool has_later_green(const goodline_mark *mark) {
    for (uint32_t index = 0; index < GOODLINE_LANDINGS; index++) {
        const goodline_landing *row = &g_line.landings[index];
        if (row->number > mark->asked && row->answer == GOODLINE_BUILT && was_green(row->number, mark->check)) return true;
    }
    return false;
}

static bool has_a_place(uint32_t check) {
    for (uint32_t index = 0; index < GOODLINE_MARKS; index++) {
        if (g_again.marks[index].state == GOODLINE_FREE || g_again.marks[index].check == check) return true;
    }
    return false;
}

static void check_no_question_lost(void) {
    for (uint32_t index = 0; index < GOODLINE_MARKS; index++) {
        const goodline_mark *mark = &g_right.marks[index];
        if (mark->state != GOODLINE_ASKED || goodline_find(&g_right, mark->asked) == 0) continue;
        if (is_owed_on(mark->asked, mark->check) || has_later_green(mark)) continue;
        require(goodline_span_of(&g_again, mark->check).count != 0 || !has_a_place(mark->check));
    }
}

static void move_good(goodline *line, uint32_t number, const uint8_t *tree) {
    goodline_fact fact = {.kind = GOODLINE_GOOD_MOVED, .landing = number};
    memcpy(fact.tree, tree, sizeof fact.tree);
    require(goodline_apply(line, &fact) == GOODLINE_APPLIED);
}

static void check_wrong_move(const goodline_step *step) {
    uint8_t other_tree[GOODLINE_TREE_BYTES];
    bool ended = step->fact.kind == GOODLINE_BUILD_ENDED;
    if (!ended && step->fact.kind != GOODLINE_GOOD_MOVED) return;
    memset(other_tree, UINT8_MAX, sizeof other_tree);
    memcpy(&g_right, &g_line, sizeof g_right);
    memcpy(&g_again, ended ? &g_before : &g_line, sizeof g_again);
    move_good(&g_again, g_line.newest, other_tree);
    require(apply(&g_again, step) == GOODLINE_APPLIED);
    if (ended) {
        move_good(&g_right, g_before.good, g_before.good_tree);
        move_good(&g_again, g_before.good, g_before.good_tree);
    }
    check_no_question_lost();
}

static void check_view(void) {
    goodline_view view = goodline_look(&g_line, &(goodline_limits){LIMIT, SECONDS}, SECONDS / 2);
    require(view.good == g_line.good && view.doubted == (g_line.doubted != 0));
    require(view.only_repairs == (view.behind >= LIMIT));
    require(view.has_good == (g_line.stands != GOODLINE_NO_GOOD));
    if (g_landed_count <= GOODLINE_LANDINGS) require(view.behind == g_landed_count - landings_up_to(g_line.good));
    require(view.behind >= g_landed_count - landings_up_to(g_line.good) && view.behind <= g_landed_count);
}

static void enter(const goodline_step *step) {
    memcpy(&g_before, &g_line, sizeof g_before);
    if (apply(&g_line, step) != GOODLINE_APPLIED) {
        require(memcmp(&g_line, &g_before, sizeof g_line) == 0);
        return;
    }
    g_accepted++;
    if (g_line.newest != g_before.newest) {
        require(g_line.newest == step->fact.landing);
        g_landed[g_landed_count] = g_line.newest;
        g_landed_count++;
    }
    check_good(&step->fact);
    check_doubt(&step->fact);
    check_marks();
    check_next();
    check_wrong_move(step);
    check_view();
}

static void check_refold(void) {
    memset(&g_again, 0, sizeof g_again);
    for (uint32_t index = 0; index < g_accepted; index++) require(apply(&g_again, &g_steps[index]) == GOODLINE_APPLIED);
    require(memcmp(&g_again, &g_line, sizeof g_line) == 0);
}

static void begin(uint32_t landings) {
    memset(&g_line, 0, sizeof g_line);
    g_accepted = 0;
    g_landed_count = 0;
    for (uint32_t landing = 1; landing <= landings; landing++) {
        goodline_step *step = &g_steps[g_accepted];
        memset(step, 0, sizeof *step);
        step->fact = (goodline_fact){.kind = GOODLINE_LANDED, .landing = landing, .time_s = landing % LIMIT};
        enter(step);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    begin(size == 0 ? 0 : data[0] * 2u);
    for (size_t at = 1; at + RECORD <= size && g_accepted < FACTS; at += RECORD) {
        fill(&g_steps[g_accepted], &data[at]);
        enter(&g_steps[g_accepted]);
    }
    check_refold();
    return 0;
}
