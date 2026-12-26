#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/src/textdiff_internal.h"
#include "lib/fmt/textdiff/textdiff.h"

typedef struct group {
    textdiff_side *side;
    uint32_t start;
    uint32_t end;
} group;

static bool is_filled(const group *now) {
    return now->end > now->start;
}

static bool are_equal(const textdiff_side *side, uint32_t one, uint32_t other) {
    return core_str_eq(textdiff_line(side, one), textdiff_line(side, other));
}

static void take_below(group *now) {
    while (now->end < now->side->count && now->side->changed[now->end]) now->end++;
}

static void take_above(group *now) {
    while (now->start > 0 && now->side->changed[now->start - 1u]) now->start--;
}

static bool step_on(group *now) {
    if (now->end == now->side->count) return false;
    now->end++;
    now->start = now->end;
    take_below(now);
    return true;
}

static void step_back(group *now) {
    now->start--;
    now->end = now->start;
    take_above(now);
}

static bool move_up(group *now) {
    textdiff_side *side = now->side;
    if (now->start == 0 || !are_equal(side, now->start - 1u, now->end - 1u)) return false;
    now->start--;
    now->end--;
    side->changed[now->start] = true;
    side->changed[now->end] = false;
    take_above(now);
    return true;
}

static bool move_down(group *now) {
    textdiff_side *side = now->side;
    if (now->end == side->count || !are_equal(side, now->start, now->end)) return false;
    side->changed[now->start] = false;
    side->changed[now->end] = true;
    now->start++;
    now->end++;
    take_below(now);
    return true;
}

static void settle_group(group *now, group *other) {
    bool meets;
    while (move_up(now)) step_back(other);
    meets = is_filled(other);
    while (move_down(now)) {
        (void)step_on(other);
        meets = meets || is_filled(other);
    }
    while (meets && !is_filled(other)) {
        (void)move_up(now);
        step_back(other);
    }
}

void textdiff_settle(textdiff_side *side, textdiff_side *others) {
    group now = {.side = side};
    group other = {.side = others};
    take_below(&now);
    take_below(&other);
    for (;;) {
        if (is_filled(&now)) settle_group(&now, &other);
        if (!step_on(&now)) return;
        (void)step_on(&other);
    }
}
