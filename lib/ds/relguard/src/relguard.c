#include "lib/ds/relguard/relguard.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/relguard/src/relguard_internal.h"

static void stop(relguard *guard, relguard_reason reason, uint64_t value, uint64_t limit) {
    guard->answer = (relguard_answer){.word = RELGUARD_STOP, .reason = reason, .value = value, .limit = limit};
}

static bool is_stopped(const relguard *guard) {
    return guard->answer.word == RELGUARD_STOP;
}

relguard_answer relguard_look(relguard *guard, uint64_t now_ns) {
    uint64_t silence_ns = now_ns > guard->heard_ns ? now_ns - guard->heard_ns : 0;
    if (is_stopped(guard)) return guard->answer;
    guard->answer = (relguard_answer){.word = RELGUARD_GO_ON};
    if (silence_ns >= guard->rule.hold_after_ns) {
        guard->answer = (relguard_answer){RELGUARD_HOLD, RELGUARD_SILENT, silence_ns, guard->rule.hold_after_ns, {0}};
    }
    if (silence_ns >= guard->rule.stop_after_ns) stop(guard, RELGUARD_SILENT, silence_ns, guard->rule.stop_after_ns);
    return guard->answer;
}

static void hear(relguard *guard, relguard_side side, uint64_t now_ns) {
    if (side != RELGUARD_OLD && now_ns > guard->heard_ns) guard->heard_ns = now_ns;
}

relguard_answer relguard_alive(relguard *guard, uint64_t now_ns) {
    if (relguard_look(guard, now_ns).word != RELGUARD_STOP) hear(guard, RELGUARD_NEW, now_ns);
    return relguard_look(guard, now_ns);
}

static void judge(relguard *guard, relguard_verdict verdict) {
    const relguard_rule *rule = &guard->rule;
    if (verdict == RELGUARD_SAME) return;
    if (verdict == RELGUARD_CHANGED) {
        guard->changed = true;
        return;
    }
    if (verdict == RELGUARD_UNCHANGED) {
        guard->unchanged++;
        if (guard->changed || guard->unchanged < rule->missing_from) return;
        stop(guard, RELGUARD_MISSING, guard->unchanged, rule->missing_from);
        return;
    }
    guard->different++;
    if (guard->different < rule->different_from) return;
    stop(guard, RELGUARD_DIFFERENT, guard->different, rule->different_from);
}

relguard_answer relguard_compared(relguard *guard, relguard_verdict verdict, uint64_t now_ns) {
    if (relguard_look(guard, now_ns).word == RELGUARD_STOP) return guard->answer;
    hear(guard, RELGUARD_NEW, now_ns);
    judge(guard, verdict);
    return relguard_look(guard, now_ns);
}

uint64_t relguard_patience_ns(const relguard *guard) {
    uint64_t limit_ns = relguard_scaled(relguard_times_largest(&guard->waits), guard->rule.late_factor);
    return limit_ns > guard->rule.late_least_ns ? limit_ns : guard->rule.late_least_ns;
}

relguard_answer relguard_waited(relguard *guard, relguard_side side, uint64_t wait_ns, uint64_t now_ns) {
    uint64_t patience_ns = relguard_patience_ns(guard);
    if (relguard_look(guard, now_ns).word == RELGUARD_STOP) return guard->answer;
    hear(guard, side, now_ns);
    if (side == RELGUARD_OLD) relguard_times_add(&guard->waits, guard->rule.late_last, wait_ns);
    else if (wait_ns > patience_ns) stop(guard, RELGUARD_LATE, wait_ns, patience_ns);
    return relguard_look(guard, now_ns);
}

static bool fills_the_window(const relguard *guard, relguard_side side) {
    uint32_t count = guard->steps[side].count;
    return count >= guard->rule.slow_least && guard->slower_for[side] >= count;
}

static void compare_middles(relguard *guard, relguard_side side) {
    const relguard_times *before = &guard->steps[RELGUARD_OLD];
    const relguard_times *now = &guard->steps[RELGUARD_NEW];
    uint64_t limit_ns = relguard_scaled(relguard_times_middle(before), guard->rule.slow_factor);
    if (now->count > 0 && relguard_times_middle(now) <= limit_ns) {
        memset(guard->slower_for, 0, sizeof guard->slower_for);
        return;
    }
    guard->slower_for[side]++;
    if (!fills_the_window(guard, RELGUARD_OLD) || !fills_the_window(guard, RELGUARD_NEW)) return;
    stop(guard, RELGUARD_SLOW, relguard_times_middle(now), limit_ns);
}

static void forget_steps_without_the_other_side(relguard *guard, relguard_side side) {
    relguard_side other = side == RELGUARD_OLD ? RELGUARD_NEW : RELGUARD_OLD;
    if (guard->steps[other].count == 0) guard->steps[side].count = 0;
}

relguard_answer relguard_took(relguard *guard, relguard_side side, uint64_t step_ns, uint64_t now_ns) {
    relguard_side known = side == RELGUARD_OLD ? RELGUARD_OLD : RELGUARD_NEW;
    if (relguard_look(guard, now_ns).word == RELGUARD_STOP) return guard->answer;
    hear(guard, known, now_ns);
    forget_steps_without_the_other_side(guard, known);
    relguard_times_add(&guard->steps[known], guard->rule.slow_last, step_ns);
    compare_middles(guard, known);
    return relguard_look(guard, now_ns);
}

static void compare_rates(relguard *guard, const relguard_figure *figure) {
    if (!relguard_figure_stops(guard, figure)) return;
    stop(guard, RELGUARD_WORSE, figure->sums[RELGUARD_NEW].cases, relguard_stops_from(guard, figure));
    memcpy(guard->answer.name, figure->name, sizeof figure->name);
}

relguard_answer relguard_count(relguard *guard, const relguard_row *row, uint64_t now_ns) {
    if (relguard_look(guard, now_ns).word == RELGUARD_STOP) return guard->answer;
    if (relguard_figure_add(guard, row)) {
        hear(guard, row->side, now_ns);
        compare_rates(guard, relguard_find(guard, row->name));
    } else {
        guard->refused = true;
    }
    return relguard_look(guard, now_ns);
}

relguard_answer relguard_died(relguard *guard) {
    if (!is_stopped(guard)) stop(guard, RELGUARD_DIED, 1, 1);
    return guard->answer;
}

relguard_answer relguard_asked(relguard *guard) {
    if (!is_stopped(guard)) stop(guard, RELGUARD_ASKED, 1, 1);
    return guard->answer;
}
