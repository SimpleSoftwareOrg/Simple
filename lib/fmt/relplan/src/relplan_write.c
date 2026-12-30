#include "lib/fmt/relplan/src/relplan_internal.h"

static void put_word(core_buf_t *into, const char *word) {
    core_buf_put_str(into, core_str_from_cstr(word));
}

static void put_hundredths(core_buf_t *into, uint32_t value) {
    static const char digits[] = "0123456789";
    uint32_t fraction = value % RELPLAN_HUNDRED;
    core_buf_put_u64(into, value / RELPLAN_HUNDRED);
    if (fraction == 0u) {
        return;
    }
    core_buf_put_char(into, '.');
    core_buf_put_char(into, digits[fraction / RELPLAN_TEN]);
    if (fraction % RELPLAN_TEN != 0u) {
        core_buf_put_char(into, digits[fraction % RELPLAN_TEN]);
    }
}

static bool put_share(core_buf_t *into, const relplan_step *step) {
    if (relplan_bad_text(step->property)) {
        return false;
    }
    if (step->property.len > 0u && (step->parts != 0u || !relplan_name_ok(step->property, RELPLAN_NAME_BYTES, false))) {
        return false;
    }
    core_buf_put_char(into, ' ');
    if (step->property.len > 0u) {
        core_buf_put_str(into, step->property);
        core_buf_put_char(into, '=');
        core_buf_put_u64(into, step->value);
        return true;
    }
    put_hundredths(into, step->parts);
    core_buf_put_char(into, '%');
    return true;
}

static bool put_wait(core_buf_t *into, uint32_t wait_s) {
    if (wait_s == 0u) {
        return true;
    }
    uint32_t unit = RELPLAN_MINUTE_S;
    char letter = 'm';
    if (wait_s % RELPLAN_DAY_S == 0u) {
        unit = RELPLAN_DAY_S;
        letter = 'd';
    } else if (wait_s % RELPLAN_HOUR_S == 0u) {
        unit = RELPLAN_HOUR_S;
        letter = 'h';
    } else if (wait_s % RELPLAN_MINUTE_S != 0u) {
        return false;
    }
    put_word(into, " wait ");
    core_buf_put_u64(into, wait_s / unit);
    core_buf_put_char(into, letter);
    return true;
}

static bool put_figures(core_buf_t *into, const relplan_step *step) {
    for (uint32_t place = 0; place < step->figure_count; place++) {
        const relplan_figure *figure = &step->figures[place];
        if (relplan_bad_text(figure->name) || !relplan_name_ok(figure->name, RELPLAN_FIGURE_BYTES, true)) {
            return false;
        }
        put_word(into, " errors=");
        core_buf_put_str(into, figure->name);
        if (figure->most != RELPLAN_MAX_USUAL) {
            put_word(into, " max=");
            put_hundredths(into, figure->most);
        }
        if (figure->cases != RELPLAN_CASES_USUAL) {
            put_word(into, " cases=");
            core_buf_put_u64(into, figure->cases);
        }
    }
    return true;
}

static bool same_figures(const relplan_step *left, const relplan_step *right) {
    if (left->figure_count != right->figure_count) {
        return false;
    }
    for (uint32_t place = 0u; place < left->figure_count; place++) {
        const relplan_figure *first = &left->figures[place];
        const relplan_figure *second = &right->figures[place];
        if (!core_str_eq(first->name, second->name) || first->most != second->most || first->cases != second->cases) {
            return false;
        }
    }
    return true;
}

static bool same_share(const relplan_step *left, const relplan_step *right) {
    if (!core_str_eq(left->property, right->property)) {
        return false;
    }
    return left->value == right->value && left->parts == right->parts;
}

static bool same_step(const relplan_step *left, const relplan_step *right) {
    if (left->kind != right->kind || !same_share(left, right)) {
        return false;
    }
    if (left->wait_s != right->wait_s || left->answers != right->answers) {
        return false;
    }
    if (left->good != right->good || left->yes != right->yes) {
        return false;
    }
    return same_figures(left, right);
}

static bool check_written_line(core_buf_t *into, size_t start, const relplan_step *step) {
    if (core_buf_overflow(into)) {
        return false;
    }
    core_str_t whole = core_buf_str(into);
    core_str_t line = {whole.ptr + start, whole.len - start - 1u};
    relplan_step again;
    relplan_refusal why;
    relplan_cursor cursor = {.rest = (core_str_t){0}, .line = 1u, .why = &why};
    if (!relplan_line_ok(line) || line.len == 0u || line.ptr[line.len - 1u] == ' ') {
        return false;
    }
    return relplan_read_step(&cursor, line, &again) && same_step(step, &again);
}

static bool put_conditions(core_buf_t *into, const relplan_step *step) {
    if (!put_wait(into, step->wait_s)) {
        return false;
    }
    if (step->answers != 0u) {
        put_word(into, " answers ");
        core_buf_put_u64(into, step->answers);
    }
    if (step->good) {
        put_word(into, " good");
    }
    if (!put_figures(into, step)) {
        return false;
    }
    if (step->yes) {
        put_word(into, " yes");
    }
    return true;
}

static bool put_step(core_buf_t *into, const relplan_step *step) {
    size_t start = core_buf_len(into);
    put_word(into, "step ");
    put_word(into, relplan_kind_word(step->kind));
    if (step->kind == RELPLAN_SHARE && !put_share(into, step)) {
        return false;
    }
    if (!put_conditions(into, step)) {
        return false;
    }
    core_buf_put_char(into, '\n');
    return check_written_line(into, start, step);
}

static bool plan_shape_ok(const relplan *plan) {
    if (!relplan_way_valid(plan->way) || plan->count == 0u || plan->count > RELPLAN_STEPS) {
        return false;
    }
    for (uint32_t place = 0; place < plan->count; place++) {
        const relplan_step *step = &plan->steps[place];
        if (step->kind <= RELPLAN_NO_KIND || step->kind >= RELPLAN_KINDS || step->figure_count > RELPLAN_FIGURES) {
            return false;
        }
    }
    return true;
}

static bool restore_buf(core_buf_t *into, core_buf_t before) {
    core_buf_truncate(into, core_buf_len(&before));
    *into = before;
    return false;
}

static bool write_body(const relplan *plan, core_buf_t *into, core_buf_t before) {
    put_word(into, "relplan 1\n");
    for (uint32_t place = 0; place < plan->count; place++) {
        if (!put_step(into, &plan->steps[place])) {
            return restore_buf(into, before);
        }
    }
    put_word(into, "end\n");
    if (core_buf_overflow(into) || core_buf_len(into) - core_buf_len(&before) > RELPLAN_BYTES) {
        return restore_buf(into, before);
    }
    return true;
}

bool relplan_write(const relplan *plan, core_buf_t *into) {
    relplan_refusal why;
    if (plan == NULL || into == NULL || core_buf_overflow(into)) {
        return false;
    }
    if (!plan_shape_ok(plan) || !relplan_rules(plan, &why)) {
        return false;
    }
    return write_body(plan, into, *into);
}
