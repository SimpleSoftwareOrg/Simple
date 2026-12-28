#include "lib/view/facelist/src/face_list_internal.h"

typedef struct face_list_wide_keep {
    uint32_t keep_one;
    uint32_t keep_two;
    uint32_t dropped;
} face_list_wide_keep;

uint32_t face_list_least(uint8_t kind) {
    static const uint32_t widths[] = {
        [ROWS_COLUMN_WORDS] = 160,
        [ROWS_COLUMN_NUMBER] = 64,
        [ROWS_COLUMN_MONEY] = 96,
        [ROWS_COLUMN_DAY] = 96,
        [ROWS_COLUMN_MOMENT] = 144,
        [ROWS_COLUMN_CLOCK] = 56,
        [ROWS_COLUMN_STATE] = 120,
    };
    return kind < sizeof widths / sizeof widths[0] ? widths[kind] : 0;
}

uint8_t face_list_weight(uint8_t kind) {
    static const uint8_t weights[] = {
        [ROWS_COLUMN_WORDS] = 9,
        [ROWS_COLUMN_NUMBER] = 4,
        [ROWS_COLUMN_MONEY] = 5,
        [ROWS_COLUMN_DAY] = 5,
        [ROWS_COLUMN_MOMENT] = 8,
        [ROWS_COLUMN_CLOCK] = 3,
        [ROWS_COLUMN_STATE] = 7,
    };
    return kind < sizeof weights / sizeof weights[0] ? weights[kind] : 0;
}

bool face_list_has_right(const face_list_plan *plan) {
    return plan->count >= FACE_LIST_TOP_MAX && plan->columns[1].field->kind != ROWS_COLUMN_STATE;
}

const rows_field *face_list_pair_value(const rows_table *table, const rows_field *field) {
    if (field->words_of == 0) return NULL;
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *other = &table->columns[index];
        if (other->shape == field->shape && other->key == field->words_of) return other;
    }
    return NULL;
}

const rows_field *face_list_pair_words(const rows_table *table, const rows_field *field) {
    if (field->words_of != 0 || field->key == 0) return NULL;
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *other = &table->columns[index];
        if (other->shape == field->shape && other->words_of == field->key && other->kind != ROWS_COLUMN_SHARE) return other;
    }
    return NULL;
}

static bool face_list_pair_wide_ok(const rows_table *table, const rows_field *field) {
    if (field->words_of != 0) {
        const rows_field *value = face_list_pair_value(table, field);
        if (value == NULL) return true;
        if (value->rank == ROWS_RANK_ALWAYS) return false;
        return !(value->rank == ROWS_RANK_WIDE && field->rank == ROWS_RANK_WIDE);
    }
    const rows_field *words = face_list_pair_words(table, field);
    if (words == NULL) return true;
    return !(field->rank == ROWS_RANK_WIDE && words->rank == ROWS_RANK_ALWAYS);
}

static bool face_list_pair_phone_ok(const rows_table *table, const rows_field *field) {
    if (field->words_of == 0) return true;
    const rows_field *value = face_list_pair_value(table, field);
    return value == NULL || value->rank != ROWS_RANK_ALWAYS;
}

static bool face_list_shown(const face_list_ask *ask, const rows_field *field) {
    if (field->shape != ask->table->shape || face_list_least(field->kind) == 0) return false;
    if (field->rank != ROWS_RANK_ALWAYS && field->rank != ROWS_RANK_WIDE) return false;
    if (face_list_class_left_out(ask->classes_left_out, field->class)) return false;
    return face_list_pair_wide_ok(ask->table, field);
}

static face_list_fault face_list_check_ask(const face_list_ask *ask) {
    face_list_meta meta = face_list_ask_meta(ask);
    if (ask->room < FACE_LIST_ROOM_LEAST || ask->rows == 0 || ask->rows > FACE_LIST_ROWS_MAX) return FACE_LIST_WRONG_ASK;
    if (!face_list_check_meta(&meta)) return FACE_LIST_WRONG_ASK;
    if (ask->table == NULL || !rows_table_sound(ask->table) || !rows_table_told(ask->table)) return FACE_LIST_UNTOLD;
    return FACE_LIST_MADE;
}

static face_list_fault face_list_check_opens(const face_list_ask *ask) {
    if (ask->opens == NULL) return FACE_LIST_MADE;
    const rows_field *link = rows_table_column(ask->table, ask->table->shape, core_str_from_cstr(ask->opens));
    if (link == NULL || link->kind != ROWS_COLUMN_LINK) return FACE_LIST_NO_LINK;
    if (!rows_table_ids(ask->table, ask->table->shape)) return FACE_LIST_NO_ID;
    return FACE_LIST_MADE;
}

static bool face_list_phone_eligible(const face_list_shape_view *view, const rows_field *field) {
    if (field->shape != view->shape || face_list_least(field->kind) == 0) return false;
    if (field->rank != ROWS_RANK_ALWAYS) return false;
    if (face_list_class_left_out(view->classes_left_out, field->class)) return false;
    return face_list_pair_phone_ok(view->table, field);
}

static bool face_list_in_top(const face_list_phone_pick *pick, const rows_field *field) {
    for (uint32_t index = 0; index < pick->top_count; index++) {
        if (pick->top[index] == field) return true;
    }
    return false;
}

static void face_list_phone_below(const face_list_shape_view *view, face_list_phone_pick *pick, bool states_only) {
    for (uint32_t index = 0; index < view->table->column_count; index++) {
        const rows_field *field = &view->table->columns[index];
        if (!face_list_phone_eligible(view, field) || (field->kind == ROWS_COLUMN_STATE) != states_only) continue;
        if (states_only && pick->top_count == 0) {
            pick->top[pick->top_count] = field;
            pick->top_count++;
        } else if (!face_list_in_top(pick, field) && pick->below_count < FACE_LIST_LINES_MAX) {
            pick->below[pick->below_count] = field;
            pick->below_count++;
        }
    }
}

void face_list_pick_phone(const face_list_shape_view *view, face_list_phone_pick *pick) {
    *pick = (face_list_phone_pick){0};
    for (uint32_t index = 0; index < view->table->column_count; index++) {
        const rows_field *field = &view->table->columns[index];
        if (!face_list_phone_eligible(view, field)) continue;
        pick->total++;
        if (field->kind != ROWS_COLUMN_STATE && pick->top_count < FACE_LIST_TOP_MAX) {
            pick->top[pick->top_count] = field;
            pick->top_count++;
        }
    }
    if (pick->total == 0) return;
    face_list_phone_below(view, pick, true);
    face_list_phone_below(view, pick, false);
}

static void face_list_phone_store(face_list_plan *plan, const face_list_phone_pick *pick) {
    for (uint32_t index = 0; index < pick->top_count; index++) {
        plan->columns[plan->count] = (face_list_column){.field = pick->top[index], .weight = face_list_weight(pick->top[index]->kind)};
        plan->count++;
    }
    for (uint32_t index = 0; index < pick->below_count; index++) {
        plan->columns[plan->count] = (face_list_column){.field = pick->below[index], .weight = face_list_weight(pick->below[index]->kind)};
        plan->count++;
    }
    plan->dropped = pick->total - plan->count;
}

static face_list_fault face_list_plan_phone(const face_list_ask *ask, face_list_plan *plan) {
    face_list_shape_view view = {.table = ask->table, .shape = ask->table->shape, .classes_left_out = ask->classes_left_out};
    face_list_phone_pick pick;
    face_list_pick_phone(&view, &pick);
    if (pick.total == 0) return FACE_LIST_NO_COLUMN;
    face_list_phone_store(plan, &pick);
    return FACE_LIST_MADE;
}

static uint32_t face_list_step_room(uint32_t room) {
    if (room >= FACE_LIST_STEP_FOUR) return FACE_LIST_STEP_FOUR;
    if (room >= FACE_LIST_STEP_THREE) return FACE_LIST_STEP_THREE;
    if (room >= FACE_LIST_STEP_TWO) return FACE_LIST_STEP_TWO;
    if (room >= FACE_LIST_STEP_ONE) return FACE_LIST_STEP_ONE;
    return room;
}

static uint32_t face_list_wide_available(const face_list_ask *ask, uint32_t step_room, uint32_t count) {
    uint32_t inset = ask->opens != NULL ? FACE_LIST_INSET : 0U;
    uint32_t children = count + (ask->opens != NULL ? 1U : 0U);
    uint32_t gaps = children > 1U ? (children - 1U) * FACE_LIST_GAP : 0U;
    uint32_t fixed = FACE_LIST_SPARE + FACE_LIST_BAR + inset + gaps;
    return step_room > fixed ? step_room - fixed : 0U;
}

static void face_list_wide_fill(const face_list_ask *ask, face_list_plan *plan, uint32_t step_room) {
    uint32_t available = face_list_wide_available(ask, step_room, plan->count);
    uint32_t total = ask->opens != NULL ? FACE_LIST_ARROW_WEIGHT : 0U;
    for (uint32_t index = 0; index < plan->count; index++) total += plan->columns[index].weight;
    for (uint32_t index = 0; index < plan->count; index++) {
        plan->columns[index].pixels = (available * plan->columns[index].weight) / total;
    }
}

static bool face_list_wide_fits(const face_list_plan *plan) {
    for (uint32_t index = 0; index < plan->count; index++) {
        if (plan->columns[index].pixels < face_list_least(plan->columns[index].field->kind)) return false;
    }
    return true;
}

static void face_list_drop_one(face_list_plan *plan) {
    uint32_t drop = plan->count - 1U;
    for (uint32_t index = plan->count; index > 0U; index--) {
        if (plan->columns[index - 1U].field->rank == ROWS_RANK_WIDE) {
            drop = index - 1U;
            break;
        }
    }
    for (uint32_t index = drop; index + 1U < plan->count; index++) plan->columns[index] = plan->columns[index + 1U];
    plan->count--;
    plan->dropped++;
}

static void face_list_wide_store(const face_list_ask *ask, face_list_plan *plan, const face_list_wide_keep *keep) {
    uint32_t seen_one = 0;
    uint32_t seen_two = 0;
    for (uint32_t index = 0; index < ask->table->column_count; index++) {
        const rows_field *field = &ask->table->columns[index];
        if (!face_list_shown(ask, field)) continue;
        bool take_one = field->rank == ROWS_RANK_ALWAYS && seen_one < keep->keep_one;
        bool take_two = field->rank == ROWS_RANK_WIDE && seen_two < keep->keep_two;
        if (!take_one && !take_two) continue;
        plan->columns[plan->count] = (face_list_column){.field = field, .weight = face_list_weight(field->kind)};
        plan->count++;
        seen_one += take_one ? 1 : 0;
        seen_two += take_two ? 1 : 0;
    }
    plan->dropped = keep->dropped;
    plan->wide = true;
}

static void face_list_wide_cap(face_list_wide_keep *keep) {
    if (keep->keep_one + keep->keep_two <= FACE_LIST_COLUMNS_MAX) return;
    uint32_t excess = keep->keep_one + keep->keep_two - FACE_LIST_COLUMNS_MAX;
    uint32_t drop_two = excess < keep->keep_two ? excess : keep->keep_two;
    uint32_t drop_one = excess - drop_two;
    keep->keep_two -= drop_two;
    keep->keep_one -= drop_one;
    keep->dropped += excess;
}

static face_list_wide_keep face_list_wide_count(const face_list_ask *ask) {
    face_list_wide_keep keep = {0};
    for (uint32_t index = 0; index < ask->table->column_count; index++) {
        const rows_field *field = &ask->table->columns[index];
        if (!face_list_shown(ask, field)) continue;
        if (field->rank == ROWS_RANK_ALWAYS) {
            keep.keep_one++;
        } else {
            keep.keep_two++;
        }
    }
    return keep;
}

static face_list_fault face_list_plan_wide(const face_list_ask *ask, face_list_plan *plan) {
    uint32_t step_room = face_list_step_room(ask->room);
    face_list_wide_keep keep = face_list_wide_count(ask);
    if (keep.keep_one + keep.keep_two == 0U) return FACE_LIST_NO_COLUMN;
    face_list_wide_cap(&keep);
    face_list_wide_store(ask, plan, &keep);
    face_list_wide_fill(ask, plan, step_room);
    while (plan->count > 1U && !face_list_wide_fits(plan)) {
        face_list_drop_one(plan);
        face_list_wide_fill(ask, plan, step_room);
    }
    return FACE_LIST_MADE;
}

face_list_fault face_list_planned(const face_list_ask *ask, face_list_plan *plan) {
    if (ask == NULL || plan == NULL) return FACE_LIST_WRONG_ASK;
    *plan = (face_list_plan){0};
    face_list_fault fault = face_list_check_ask(ask);
    if (fault != FACE_LIST_MADE) return fault;
    fault = ask->room >= FACE_LIST_WIDE_FROM ? face_list_plan_wide(ask, plan) : face_list_plan_phone(ask, plan);
    if (fault != FACE_LIST_MADE) return fault;
    return face_list_check_opens(ask);
}
