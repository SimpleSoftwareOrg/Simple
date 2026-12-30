#include "lib/view/facelist/src/face_detail_internal.h"

face_list_meta face_detail_ask_meta(const face_detail_ask *ask) {
    return (face_list_meta){
        .name = ask->name,
        .read = ask->read,
        .arguments = ask->arguments,
        .title = ask->title,
        .icon = ask->icon,
        .rows = 1,
    };
}

static face_list_fault face_detail_check_ask(const face_detail_ask *ask) {
    face_list_meta meta = face_detail_ask_meta(ask);
    if (!face_list_check_meta(&meta)) return FACE_LIST_WRONG_ASK;
    if (ask->list_count > FACE_DETAIL_LISTS_MAX) return FACE_LIST_WRONG_ASK;
    if (ask->list_count > 0 && ask->lists == NULL) return FACE_LIST_WRONG_ASK;
    if (ask->table == NULL || !rows_table_sound(ask->table) || !rows_table_told(ask->table)) return FACE_LIST_UNTOLD;
    return FACE_LIST_MADE;
}

static bool face_detail_column_shown(uint16_t shape, const rows_field *field) {
    if (field->shape != shape || face_list_least(field->kind) == 0) return false;
    return field->rank >= ROWS_RANK_ALWAYS && field->rank <= ROWS_RANK_THING;
}

static void face_detail_store_list(face_detail_list_pick *pick, const face_list_phone_pick *raw) {
    for (uint32_t index = 0; index < raw->top_count; index++) {
        pick->columns[pick->count] = raw->top[index];
        pick->count++;
    }
    for (uint32_t index = 0; index < raw->below_count; index++) {
        pick->columns[pick->count] = raw->below[index];
        pick->count++;
    }
    pick->top_count = raw->top_count;
    pick->below_count = raw->below_count;
    pick->has_right = raw->top_count >= FACE_LIST_TOP_MAX;
    pick->open = pick->count > 0;
}

void face_detail_pick_list(const face_detail_ask *ask, uint32_t list_index, face_detail_list_pick *pick) {
    const face_detail_list *spec = &ask->lists[list_index];
    const rows_list *found = rows_table_list(ask->table, ask->table->shape, core_str_from_cstr(spec->name));
    face_list_shape_view view = {.table = ask->table, .shape = found->shape, .classes_left_out = ask->classes_left_out};
    face_list_phone_pick raw;
    *pick = (face_detail_list_pick){.list = found};
    if (spec->opens != NULL) {
        const rows_field *link = rows_table_column(ask->table, found->shape, core_str_from_cstr(spec->opens));
        if (link != NULL && !face_list_class_left_out(ask->classes_left_out, link->class)) pick->link = link;
    }
    face_list_pick_phone(&view, &raw);
    face_detail_store_list(pick, &raw);
}

static bool face_detail_list_seen(const face_detail_ask *ask, uint32_t stop, const rows_list *found) {
    for (uint32_t index = 0; index < stop; index++) {
        const rows_list *earlier = rows_table_list(ask->table, ask->table->shape, core_str_from_cstr(ask->lists[index].name));
        if (earlier == found) return true;
    }
    return false;
}

static face_list_fault face_detail_check_list(const face_detail_ask *ask, uint32_t index) {
    const face_detail_list *spec = &ask->lists[index];
    if (spec->name == NULL || !face_list_text_present(spec->title)) return FACE_LIST_WRONG_ASK;
    const rows_list *found = rows_table_list(ask->table, ask->table->shape, core_str_from_cstr(spec->name));
    if (found == NULL || face_detail_list_seen(ask, index, found)) return FACE_LIST_WRONG_ASK;
    if (spec->opens == NULL) return FACE_LIST_MADE;
    const rows_field *link = rows_table_column(ask->table, found->shape, core_str_from_cstr(spec->opens));
    if (link == NULL || link->kind != ROWS_COLUMN_LINK) return FACE_LIST_NO_LINK;
    return rows_table_ids(ask->table, found->shape) ? FACE_LIST_MADE : FACE_LIST_NO_ID;
}

static face_list_fault face_detail_check_headline(const face_detail_ask *ask, const rows_field **skip) {
    *skip = NULL;
    if (ask->headline == NULL) return FACE_LIST_MADE;
    const rows_field *field = rows_table_column(ask->table, ask->table->shape, core_str_from_cstr(ask->headline));
    if (field == NULL || field->kind != ROWS_COLUMN_WORDS) return FACE_LIST_WRONG_ASK;
    *skip = field;
    return FACE_LIST_MADE;
}

static void face_detail_add_fact(face_detail_plan *plan, const rows_field *field) {
    if (plan->count >= FACE_DETAIL_FACTS_MAX) {
        plan->dropped++;
        return;
    }
    plan->facts[plan->count] = field;
    plan->count++;
}

static const rows_field *face_detail_resolve_fact(const face_detail_ask *ask, const rows_field *field, const rows_field *skip) {
    if (field->words_of != 0) {
        const rows_field *value = face_list_pair_value(ask->table, field);
        if (value != NULL && face_detail_column_shown(ask->table->shape, value)) return NULL;
        return field;
    }
    const rows_field *words = face_list_pair_words(ask->table, field);
    if (words != NULL && words != skip && face_detail_column_shown(ask->table->shape, words)) return words;
    return field;
}

static void face_detail_pick_facts(const face_detail_ask *ask, face_detail_plan *plan, const rows_field *skip) {
    static const uint8_t ranks[FACE_DETAIL_RANKS] = {ROWS_RANK_ALWAYS, ROWS_RANK_WIDE, ROWS_RANK_THING};
    for (uint32_t rank_index = 0; rank_index < FACE_DETAIL_RANKS; rank_index++) {
        uint8_t rank = ranks[rank_index];
        for (uint32_t index = 0; index < ask->table->column_count; index++) {
            const rows_field *field = &ask->table->columns[index];
            if (field == skip || field->rank != rank) continue;
            if (!face_detail_column_shown(ask->table->shape, field)) continue;
            if (face_list_class_left_out(ask->classes_left_out, field->class)) continue;
            const rows_field *shown = face_detail_resolve_fact(ask, field, skip);
            if (shown != NULL) face_detail_add_fact(plan, shown);
        }
    }
}

static uint32_t face_detail_shown_lists(const face_detail_ask *ask) {
    uint32_t shown = 0;
    for (uint32_t index = 0; index < ask->list_count; index++) {
        face_detail_list_pick pick;
        face_detail_pick_list(ask, index, &pick);
        if (pick.open) shown |= UINT32_C(1) << index;
    }
    return shown;
}

face_list_fault face_detail_build_summary(const face_detail_ask *ask, face_detail_summary *summary) {
    *summary = (face_detail_summary){0};
    face_list_fault fault = face_detail_check_ask(ask);
    if (fault != FACE_LIST_MADE) return fault;
    const rows_field *skip = NULL;
    fault = face_detail_check_headline(ask, &skip);
    if (fault != FACE_LIST_MADE) return fault;
    for (uint32_t index = 0; index < ask->list_count; index++) {
        fault = face_detail_check_list(ask, index);
        if (fault != FACE_LIST_MADE) return fault;
    }
    face_detail_pick_facts(ask, &summary->facts, skip);
    summary->lists_shown = face_detail_shown_lists(ask);
    if (summary->facts.count == 0 && summary->lists_shown == 0) return FACE_LIST_NO_COLUMN;
    return FACE_LIST_MADE;
}

face_list_fault face_detail_planned(const face_detail_ask *ask, face_detail_plan *plan) {
    if (ask == NULL || plan == NULL) return FACE_LIST_WRONG_ASK;
    *plan = (face_detail_plan){0};
    face_detail_summary summary;
    face_list_fault fault = face_detail_build_summary(ask, &summary);
    if (fault != FACE_LIST_MADE) return fault;
    *plan = summary.facts;
    return FACE_LIST_MADE;
}

face_list_fault face_detail_write(const face_detail_ask *ask, core_buf_t *out) {
    face_detail_summary summary;
    if (ask == NULL || out == NULL) return FACE_LIST_WRONG_ASK;
    face_list_fault fault = face_detail_build_summary(ask, &summary);
    if (fault != FACE_LIST_MADE) return fault;
    size_t start = core_buf_len(out);
    if (core_buf_overflow(out)) return FACE_LIST_TOO_LONG;
    return face_detail_emit(ask, &summary, out, start);
}
