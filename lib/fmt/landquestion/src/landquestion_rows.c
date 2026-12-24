#include "lib/fmt/landquestion/src/landquestion_rows.h"

#include <stdbool.h>
#include <stddef.h>

#include "lib/fmt/landquestion/src/landquestion_values.h"

enum { LANDQUESTION_PARTS = 2 };

typedef struct landquestion_row {
    const char *mark;
    landquestion_part parts[LANDQUESTION_PARTS];
} landquestion_row;

static const landquestion_row landquestion_rows[] = {
    {"landing question 1", {{LANDQUESTION_AS_NOTHING, 0}}},
    {"use", {{LANDQUESTION_AS_USE, offsetof(landquestion, use)}}},
    {"tree", {{LANDQUESTION_AS_TREE, offsetof(landquestion, tree)}}},
    {"ahead", {{LANDQUESTION_AS_TREE, offsetof(landquestion, tree_ahead)}}},
    {"targets", {{LANDQUESTION_AS_NUMBER, offsetof(landquestion, target_count)}, {LANDQUESTION_AS_DIGEST, offsetof(landquestion, targets)}}},
    {"checks", {{LANDQUESTION_AS_NUMBER, offsetof(landquestion, required_checks_ahead)}}},
    {"gone", {{LANDQUESTION_AS_NUMBER, offsetof(landquestion, gone_count)}, {LANDQUESTION_AS_DIGEST, offsetof(landquestion, gone)}}},
    {"rules", {{LANDQUESTION_AS_DIGEST, offsetof(landquestion, rules_ahead)}}},
    {"tools", {{LANDQUESTION_AS_DIGEST, offsetof(landquestion, image_ahead)}, {LANDQUESTION_AS_DIGEST, offsetof(landquestion, program_ahead)}}},
    {"judge", {{LANDQUESTION_AS_DIGEST, offsetof(landquestion, judge)}}},
};

enum { LANDQUESTION_ROWS = sizeof landquestion_rows / sizeof landquestion_rows[0] };

static bool landquestion_line_next(core_str_t *rest, core_str_t *line) {
    return core_str_split_once(*rest, core_str_from_cstr("\n"), line, rest);
}

static size_t landquestion_row_of(core_str_t line) {
    core_str_t mark;
    size_t row = 1;
    if (core_str_eq(line, core_str_from_cstr(landquestion_rows[0].mark))) {
        return 0;
    }
    (void)core_str_split_once(line, core_str_from_cstr(" "), &mark, NULL);
    while (row < LANDQUESTION_ROWS && !core_str_eq(mark, core_str_from_cstr(landquestion_rows[row].mark))) {
        row++;
    }
    return row;
}

static bool landquestion_row_follows(core_str_t rest, size_t wanted) {
    core_str_t line;
    while (landquestion_line_next(&rest, &line)) {
        if (landquestion_row_of(line) == wanted) {
            return true;
        }
    }
    return false;
}

static landquestion_refusal landquestion_place_check(core_str_t line, core_str_t rest, size_t wanted) {
    size_t row = landquestion_row_of(line);
    if (row == wanted) {
        return LANDQUESTION_FINE;
    }
    if (row < wanted) {
        return LANDQUESTION_LINE_TWICE;
    }
    if (row == LANDQUESTION_ROWS) {
        return LANDQUESTION_LINE_UNKNOWN;
    }
    return landquestion_row_follows(rest, wanted) ? LANDQUESTION_WRONG_ORDER : LANDQUESTION_LINE_MISSING;
}

static landquestion_refusal landquestion_row_take(core_str_t line, landquestion *question, const landquestion_row *row) {
    core_str_t rest;
    landquestion_refusal refusal;
    core_str_t space = core_str_from_cstr(" ");
    (void)core_str_split_once(line, space, NULL, &rest);
    if (row->parts[1].shape == LANDQUESTION_AS_NOTHING) {
        return landquestion_value_take(rest, question, row->parts[0]);
    }
    (void)core_str_split_once(rest, space, &line, &rest);
    refusal = landquestion_value_take(line, question, row->parts[0]);
    return refusal == LANDQUESTION_FINE ? landquestion_value_take(rest, question, row->parts[1]) : refusal;
}

static landquestion_refusal landquestion_next_take(core_str_t *rest, landquestion *question, size_t row) {
    core_str_t line;
    landquestion_refusal refusal;
    if (rest->len == 0u) {
        return LANDQUESTION_LINE_MISSING;
    }
    if (!landquestion_line_next(rest, &line)) {
        return LANDQUESTION_LINE_CUT;
    }
    refusal = landquestion_place_check(line, *rest, row);
    return refusal == LANDQUESTION_FINE ? landquestion_row_take(line, question, &landquestion_rows[row]) : refusal;
}

static landquestion_refusal landquestion_end_check(core_str_t rest) {
    core_str_t line;
    if (rest.len == 0u) {
        return LANDQUESTION_FINE;
    }
    (void)landquestion_line_next(&rest, &line);
    return landquestion_row_of(line) < LANDQUESTION_ROWS ? LANDQUESTION_LINE_TWICE : LANDQUESTION_TEXT_AFTER_END;
}

landquestion_refusal landquestion_rows_take(core_str_t text, landquestion *question) {
    core_str_t line;
    if (!landquestion_line_next(&text, &line) || !core_str_eq(line, core_str_from_cstr(landquestion_rows[0].mark))) {
        return LANDQUESTION_UNKNOWN_FORM;
    }
    for (size_t row = 1; row < LANDQUESTION_ROWS; row++) {
        landquestion_refusal refusal = landquestion_next_take(&text, question, row);
        if (refusal != LANDQUESTION_FINE) {
            return refusal;
        }
    }
    return landquestion_end_check(text);
}

void landquestion_rows_put(core_buf_t *into, const landquestion *question) {
    for (size_t row = 0; row < LANDQUESTION_ROWS; row++) {
        core_buf_put_str(into, core_str_from_cstr(landquestion_rows[row].mark));
        for (size_t part = 0; part < LANDQUESTION_PARTS && landquestion_rows[row].parts[part].shape != LANDQUESTION_AS_NOTHING; part++) {
            core_buf_put_char(into, ' ');
            landquestion_value_put(into, question, landquestion_rows[row].parts[part]);
        }
        core_buf_put_char(into, '\n');
    }
}
