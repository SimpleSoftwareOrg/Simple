#include <string.h>

#include "lib/fmt/relplan/src/relplan_internal.h"

static bool fail_plan(relplan *plan) {
    memset(plan, 0, sizeof *plan);
    return false;
}

static bool next_line(relplan_cursor *cursor, core_str_t *line) {
    cursor->line++;
    if (!core_str_split_once(cursor->rest, core_str_from_cstr("\n"), line, &cursor->rest)) {
        return relplan_refuse(cursor, RELPLAN_CUT, (core_str_t){0});
    }
    if (!relplan_line_ok(*line)) {
        return relplan_refuse(cursor, RELPLAN_BAD_BYTE, (core_str_t){0});
    }
    if (line->len == 0u || line->ptr[line->len - 1u] == ' ') {
        return relplan_refuse(cursor, RELPLAN_BAD_SPACE, (core_str_t){0});
    }
    return true;
}

static bool read_body(relplan_cursor *cursor, relplan *plan) {
    core_str_t line;
    for (;;) {
        if (!next_line(cursor, &line)) {
            return false;
        }
        if (relplan_same(line, "end")) {
            return cursor->rest.len == 0u ? true : relplan_refuse(cursor, RELPLAN_AFTER_END, (core_str_t){0});
        }
        if (plan->count == RELPLAN_STEPS) {
            return relplan_refuse(cursor, RELPLAN_TOO_MANY, (core_str_t){0});
        }
        if (!relplan_read_step(cursor, line, &plan->steps[plan->count])) {
            return false;
        }
        plan->count++;
    }
}

static void clear_outputs(relplan *plan, relplan_refusal *why) {
    if (why != NULL) {
        memset(why, 0, sizeof *why);
    }
    if (plan != NULL) {
        memset(plan, 0, sizeof *plan);
    }
}

static bool read_invalid(core_str_t text, relplan_way way, relplan *plan, relplan_refusal *why) {
    return plan == NULL || why == NULL || relplan_bad_text(text) || !relplan_way_valid(way);
}

bool relplan_read(core_str_t text, relplan_way way, relplan *plan, relplan_refusal *why) {
    core_str_t line;
    clear_outputs(plan, why);
    if (read_invalid(text, way, plan, why)) {
        return relplan_refuse_at(why, RELPLAN_BAD_ARGUMENT, 0u, (core_str_t){0});
    }
    if (text.len == 0u || text.len > RELPLAN_BYTES) {
        return relplan_refuse_at(why, RELPLAN_BAD_SIZE, 0u, (core_str_t){0});
    }
    plan->way = way;
    relplan_cursor cursor = {.rest = text, .line = 0u, .why = why};
    if (!next_line(&cursor, &line)) {
        return fail_plan(plan);
    }
    if (!relplan_same(line, "relplan 1")) {
        (void)relplan_refuse(&cursor, RELPLAN_BAD_VERSION, line);
        return fail_plan(plan);
    }
    return read_body(&cursor, plan) && relplan_rules(plan, why) ? true : fail_plan(plan);
}

static bool read_one_line(relplan_cursor *cursor, relplan *plan) {
    core_str_t line;
    if (!next_line(cursor, &line)) {
        return false;
    }
    if (plan->count == RELPLAN_STEPS) {
        return relplan_refuse(cursor, RELPLAN_TOO_MANY, (core_str_t){0});
    }
    if (!relplan_read_step(cursor, line, &plan->steps[plan->count])) {
        return false;
    }
    plan->count++;
    return true;
}

static bool read_lines(core_str_t text, relplan *plan, relplan_refusal *why) {
    if (text.len == 0u) {
        return relplan_refuse_at(why, RELPLAN_EMPTY, 0u, (core_str_t){0});
    }
    if (text.len > RELPLAN_BYTES) {
        return relplan_refuse_at(why, RELPLAN_BAD_SIZE, 0u, (core_str_t){0});
    }
    relplan_cursor cursor = {.rest = text, .line = 0u, .why = why};
    while (cursor.rest.len > 0u) {
        if (!read_one_line(&cursor, plan)) {
            return false;
        }
    }
    return true;
}

static bool read_beginning(core_str_t beginning, relplan *plan, relplan_refusal *why) {
    if (!read_lines(beginning, plan, why) || !relplan_rules(plan, why)) {
        return relplan_refuse_at(why, RELPLAN_BAD_BEGINNING, why->line, (core_str_t){0});
    }
    const relplan_step *last = &plan->steps[plan->count - 1u];
    if (last->kind != RELPLAN_PERSON && last->kind != RELPLAN_COPY) {
        return relplan_refuse_at(why, RELPLAN_BAD_BEGINNING, last->line, (core_str_t){0});
    }
    return true;
}

static bool check_request_kinds(const relplan *plan, uint32_t first, relplan_refusal *why) {
    for (uint32_t place = first; place < plan->count; place++) {
        relplan_kind kind = plan->steps[place].kind;
        if (kind == RELPLAN_SHADOW || kind == RELPLAN_PERSON || kind == RELPLAN_COPY) {
            return relplan_refuse_at(why, RELPLAN_NOT_IN_A_REQUEST, plan->steps[place].line, core_str_from_cstr(relplan_kind_word(kind)));
        }
    }
    return true;
}

static bool insert_tenth_day(relplan *plan, uint32_t first, relplan_refusal *why) {
    if (plan->steps[first].kind != RELPLAN_ALL) {
        return true;
    }
    if (plan->count == RELPLAN_STEPS) {
        return relplan_refuse_at(why, RELPLAN_TOO_MANY, 1u, (core_str_t){0});
    }
    size_t tail_count = plan->count - first;
    memmove(&plan->steps[first + 1u], &plan->steps[first], tail_count * sizeof plan->steps[0]);
    plan->steps[first] = (relplan_step){
        .kind = RELPLAN_SHARE,
        .line = 1u,
        .parts = RELPLAN_TENTH,
        .wait_s = RELPLAN_DAY_S,
        .good = plan->way == RELPLAN_FILE
    };
    plan->count++;
    plan->added = true;
    return true;
}

static bool request_invalid(const relplan_request *request, relplan *plan, relplan_refusal *why) {
    return request == NULL || plan == NULL || why == NULL || relplan_bad_text(request->beginning) ||
           relplan_bad_text(request->lines) || !relplan_way_valid(request->way);
}

bool relplan_after(const relplan_request *request, relplan *plan, relplan_refusal *why) {
    clear_outputs(plan, why);
    if (request_invalid(request, plan, why)) {
        return relplan_refuse_at(why, RELPLAN_BAD_ARGUMENT, 0u, (core_str_t){0});
    }
    plan->way = request->way;
    if (!read_beginning(request->beginning, plan, why)) {
        return fail_plan(plan);
    }
    uint32_t first = plan->count;
    if (!read_lines(request->lines, plan, why) || !check_request_kinds(plan, first, why)) {
        return fail_plan(plan);
    }
    if (!insert_tenth_day(plan, first, why) || !relplan_rules(plan, why)) {
        return fail_plan(plan);
    }
    return true;
}
