#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/goodline/goodline.h"

enum { RECORD = 4, FACTS = 1024, KINDS = 10, CHECKS = 20, REDS = 20, NEAR = 24, OWED_ONE_IN = 7, LIMIT = 64, SECONDS = 600, FEW = 4, HALF = 128 };

typedef struct goodline_step {
    goodline_fact fact;
    goodline_red reds[REDS];
} goodline_step;

static goodline g_line;
static goodline g_before;
static goodline g_again;
static goodline_step g_steps[FACTS];
static uint32_t g_accepted;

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

static void check_moved(void) {
    uint32_t answer = answer_of(g_line.good);
    require(g_line.good > g_before.good && g_line.doubted == 0 && answer != FACTS);
    require(memcmp(g_line.good_tree, goodline_find(&g_line, g_line.good)->tree, sizeof g_line.good_tree) == 0);
    for (uint32_t index = 0; index < g_steps[answer].fact.red_count; index++) {
        const goodline_red *red = &g_steps[answer].reds[index];
        require(!red->owed && excused(answer, red->check));
    }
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
    bool began = fact->kind == GOODLINE_WITHDRAWN && fact->landing == g_before.good;
    if (began) require(g_line.doubted != 0);
    if (!began && g_before.doubted == 0) require(g_line.doubted == 0);
    if (g_before.doubted != 0 && g_line.doubted == 0) require(fact->landing >= g_before.good && began_after_the_doubt(fact->landing));
}

static bool is_red_on(const goodline_mark *mark, uint32_t landing) {
    const goodline_landing *row = goodline_find(&g_line, landing);
    return row != 0 && (row->red_marks >> (mark - g_line.marks) & 1u) != 0;
}

static bool is_far_step(const goodline_mark *mark) {
    return mark->asked - mark->older >= GOODLINE_STRIDE || goodline_find(&g_line, mark->older - 1u) == 0;
}

static void check_span(const goodline_mark *mark) {
    goodline_span span = goodline_span_of(&g_line, mark->check);
    if (mark->state != GOODLINE_ASKED) {
        require(span.count == 0);
        return;
    }
    require(span.count >= 1 && span.count <= GOODLINE_STEPS && span.landings[span.count - 1u] == mark->asked);
    require(mark->older == 0 || span.landings[0] == mark->older);
    require(mark->green <= mark->older || mark->asked - mark->green > GOODLINE_STRIDE);
    require(mark->older == mark->asked || !is_red_on(mark, mark->older) || is_far_step(mark));
    require(goodline_find(&g_line, mark->asked) == 0 || is_red_on(mark, mark->asked));
    for (uint32_t index = 1; index < span.count; index++) require(span.landings[index] == span.landings[index - 1u] + 1u);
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

static bool is_new_question(const goodline_mark *mark, const goodline_mark *before) {
    if (mark->state != GOODLINE_ASKED) return false;
    return before->state != GOODLINE_ASKED || before->asked != mark->asked || before->older != mark->older;
}

static void check_question(const goodline_mark *mark) {
    if (was_unsteady(mark->check)) return;
    for (uint32_t back = 1; back <= GOODLINE_STRIDE && back < mark->asked - mark->older; back++) {
        uint32_t landing = mark->asked - back;
        require(goodline_find(&g_line, landing) == 0 || !was_green(landing, mark->check));
    }
    if (mark->older == mark->asked || is_far_step(mark)) return;
    require(was_green(mark->older, mark->check) || went_there(mark->older, mark->check));
}

static void check_marks(void) {
    for (uint32_t index = 0; index < GOODLINE_MARKS; index++) {
        const goodline_mark *mark = &g_line.marks[index];
        if (mark->state == GOODLINE_FREE) continue;
        check_span(mark);
        if (is_new_question(mark, &g_before.marks[index])) check_question(mark);
        require(mark->fault == 0 || (mark->state == GOODLINE_MARKED && mark->fault > mark->older && mark->fault <= mark->asked));
        for (uint32_t other = 0; other < index; other++) {
            require(g_line.marks[other].state == GOODLINE_FREE || g_line.marks[other].check != mark->check);
        }
    }
}

static void check_next(void) {
    uint32_t next = goodline_next_build(&g_line);
    goodline_fact start = {.kind = GOODLINE_BUILD_STARTED, .landing = next};
    if (next == 0) return;
    require(g_line.building == 0 && goodline_find(&g_line, next) != 0);
    if (g_line.last_built != 0 && next > g_line.last_built && next - g_line.last_built > GOODLINE_STRIDE) {
        require(goodline_find(&g_line, next - 1u) == 0);
    }
    memcpy(&g_again, &g_line, sizeof g_again);
    require(goodline_apply(&g_again, &start) == GOODLINE_APPLIED);
}

static void check_view(void) {
    goodline_view view = goodline_look(&g_line, &(goodline_limits){LIMIT, SECONDS}, SECONDS / 2);
    require(view.good == g_line.good && view.doubted == (g_line.doubted != 0));
    require(view.only_repairs == (view.behind >= LIMIT));
}

static void enter(const goodline_step *step) {
    memcpy(&g_before, &g_line, sizeof g_before);
    if (apply(&g_line, step) != GOODLINE_APPLIED) {
        require(memcmp(&g_line, &g_before, sizeof g_line) == 0);
        return;
    }
    g_accepted++;
    if (g_line.good != g_before.good) check_moved();
    check_doubt(&step->fact);
    check_marks();
    check_next();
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
