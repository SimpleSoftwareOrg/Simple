#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/landproof/landproof.h"
#include "lib/ds/landproof/src/landproof_internal.h"

static bool row_is_red(const buildask_check_row *row) {
    return row->said == BUILDASK_CHECK_RED && row->why != BUILDASK_TRIAL;
}

static bool each_red_has_its_line(const landproof_ask *ask) {
    const buildask_answer *answer = ask->answer;
    uint64_t needed = answer->red;
    if (answer->red > BUILDASK_REDS) return false;
    for (uint64_t row = 0; row < answer->check_count; row++) needed += row_is_red(&answer->checks[row]) ? 1u : 0u;
    return ask->line_count == needed;
}

static uint64_t reds_named(const buildask_answer *answer, core_str_t name) {
    uint64_t named = 0;
    for (uint64_t row = 0; row < answer->red && row < BUILDASK_REDS; row++) named += core_str_eq(answer->reds[row].name, name) ? 1u : 0u;
    for (uint64_t row = 0; row < answer->check_count; row++) {
        if (row_is_red(&answer->checks[row]) && core_str_eq(answer->checks[row].name, name)) named++;
    }
    return named;
}

static uint64_t lines_until(const landproof_ask *ask, size_t last) {
    uint64_t lines = 0;
    for (size_t line = 0; line <= last; line++) lines += core_str_eq(ask->lines[line].check, ask->lines[last].check) ? 1u : 0u;
    return lines;
}

static landproof_refusal reason_refused(const landproof_ask *ask, const landproof_line *line) {
    bool owed = line->why == LANDPROOF_OWED_BY_LANDING || line->why == LANDPROOF_OWED_BY_AGREEMENT;
    if (line->number == 0 || (!owed && line->why != LANDPROOF_UNSTEADY)) return LANDPROOF_NO_REASON;
    if (owed) return ask->question->use == LANDQUESTION_GOOD ? LANDPROOF_OWED_HOLDS_GOOD : LANDPROOF_LINES_FINE;
    if (line->number == ask->number) return LANDPROOF_OWN_ANSWER;
    return landproof_digest_same(line->tree.bytes, ask->order->question.tree.bytes) ? LANDPROOF_LINES_FINE : LANDPROOF_OTHER_TREE;
}

static landproof_refusal line_refused(const landproof_ask *ask, size_t line) {
    if (lines_until(ask, line) > reds_named(ask->answer, ask->lines[line].check)) return LANDPROOF_NOT_RED;
    return reason_refused(ask, &ask->lines[line]);
}

void landproof_lines_look(const landproof_ask *ask, landproof_view *view) {
    view->refusal = LANDPROOF_LINES_FINE;
    view->refused_line = 0;
    for (size_t line = 0; line < ask->line_count && view->refusal == LANDPROOF_LINES_FINE; line++) {
        view->refusal = line_refused(ask, line);
        view->refused_line = view->refusal == LANDPROOF_LINES_FINE ? 0 : line;
    }
}

bool landproof_lines_clear(const landproof_ask *ask, landproof_view *view) {
    landproof_lines_look(ask, view);
    return view->refusal == LANDPROOF_LINES_FINE && each_red_has_its_line(ask);
}

void landproof_strike_reds(const buildask_answer *answer, buildask_answer *room) {
    *room = *answer;
    room->red = 0;
    if (room->verdict == BUILDASK_RED) room->verdict = BUILDASK_GREEN;
    for (uint64_t row = 0; row < room->check_count; row++) {
        if (row_is_red(&room->checks[row])) room->checks[row].said = BUILDASK_CHECK_GREEN;
    }
}
