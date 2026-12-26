#include "lib/view/may/src/may_internal.h"

static bool may_text_there(const char *text) {
    return text != NULL && text[0] != '\0';
}

static bool may_same_text(const char *one, const char *other) {
    return core_str_eq(core_str_from_cstr(one), core_str_from_cstr(other));
}

const char *may_term_fault(const may_areas *areas, const may_term *term) {
    const may_area *row = may_area_of(areas, term->area);
    if (row == NULL) return "a term has an area that is not in the table";
    if (term->level != MAY_SEE && term->level != MAY_CHANGE) return "a term has an unknown level";
    if (term->reserved != 0) return "a term has a reserved byte set";
    if (!may_text_there(row->no_see) || !may_text_there(row->no_change)) return "an area has no sentence";
    return NULL;
}

bool may_term_empty(const may_term *term) {
    return term->area == 0 && term->level == 0 && term->reserved == 0;
}

static const char *may_terms_fault(const may_areas *areas, const may_need *need, size_t *count) {
    bool ended = false;
    *count = 0;
    for (size_t index = 0; index < MAY_TERMS; index++) {
        const may_term *term = &need->term[index];
        if (may_term_empty(term)) {
            ended = true;
            continue;
        }
        if (ended) return "there is a gap between the terms";
        const char *fault = may_term_fault(areas, term);
        if (fault != NULL) return fault;
        (*count)++;
    }
    return NULL;
}

static const char *may_kind_fault(const may_need *need, size_t terms) {
    bool plain = need->kind == MAY_BASIC || need->kind == MAY_OWN;
    if (plain && terms > 0) return "a need without areas has a term";
    if (need->kind == MAY_OWNER && terms > 1) return "an owner need has more than one term";
    if (need->kind == MAY_AREA && terms == 0) return "an area need has no term";
    if (need->kind == MAY_AREA && need->rule == 0) return "an area need has no rule";
    return NULL;
}

const char *may_need_fault(const may_areas *areas, const may_need *need) {
    size_t terms = 0;
    if (need->kind < MAY_BASIC || need->kind > MAY_AREA) return "a need has an unknown kind";
    if (need->rule > MAY_ANY) return "a need has an unknown rule";
    if (need->door > MAY_DOOR_HELD) return "a need has an unknown door";
    if (need->writes > 1) return "a need says neither read nor write";
    const char *fault = may_terms_fault(areas, need, &terms);
    return fault != NULL ? fault : may_kind_fault(need, terms);
}

static bool may_word_byte(unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '_';
}

static bool may_word_fits(core_str_t word) {
    for (size_t index = 0; index < word.len; index++) {
        if (!may_word_byte((unsigned char)word.ptr[index])) return false;
    }
    return word.len > 0;
}

static bool may_action_fits(const char *action) {
    core_str_t family = {NULL, 0};
    core_str_t rest = {NULL, 0};
    if (!core_str_split_once(core_str_from_cstr(action), core_str_from_cstr("."), &family, &rest)) return false;
    return may_word_fits(family) && may_word_fits(rest);
}

static const char *may_area_alone(const may_area *row) {
    if (row->number == 0 || row->armed > 1) return "an area has no number or an unknown switch";
    if (!may_word_fits(core_str_from_cstr(row->name))) return "an area has no name";
    if (!may_text_there(row->says) || !may_text_there(row->no_see) || !may_text_there(row->no_change)) return "an area has no sentence";
    return NULL;
}

static const char *may_areas_fault(const may_areas *areas) {
    if (areas == NULL || (areas->rows == NULL && areas->count > 0)) return "there is no table of areas";
    if (areas->count > MAY_AREAS_MAX) return "there are too many areas";
    for (size_t index = 0; index < areas->count; index++) {
        const may_area *row = &areas->rows[index];
        const char *fault = may_area_alone(row);
        if (fault != NULL) return fault;
        bool first = may_area_of(areas, row->number) == row && may_area_named(areas, core_str_from_cstr(row->name)) == row;
        if (!first) return "an area stands twice";
    }
    return NULL;
}

static const char *may_parts_fault(const may_needs *needs) {
    if (needs->parts == NULL || needs->part_counts == NULL) return "there is no table of needs";
    for (size_t part = 0; part < needs->part_count; part++) {
        if (needs->parts[part] == NULL) return "a part of the needs is missing";
    }
    return NULL;
}

static const char *may_rows_fault(const may_needs *needs) {
    size_t position = 0;
    const may_need *need = may_need_at(needs, position);
    while (need != NULL) {
        if (!may_action_fits(need->action)) return "an action is not two words with a dot";
        if (may_need_of(needs, core_str_from_cstr(need->action)) != need) return "an action stands twice";
        const char *fault = may_need_fault(needs->areas, need);
        if (fault != NULL) return fault;
        position++;
        need = may_need_at(needs, position);
    }
    return position == 0 ? "there is no table of needs" : NULL;
}

static bool may_argument_repeats(const may_needs *needs, size_t position) {
    const may_argument_row *row = &needs->arguments[position];
    for (size_t index = 0; index < position; index++) {
        const may_argument_row *other = &needs->arguments[index];
        if (may_same_text(row->action, other->action) && may_same_text(row->argument, other->argument)) return true;
    }
    return false;
}

static const char *may_arguments_fault(const may_needs *needs) {
    if (needs->arguments == NULL) return needs->argument_count == 0 ? NULL : "there is no table of arguments";
    for (size_t index = 0; index < needs->argument_count; index++) {
        const may_argument_row *row = &needs->arguments[index];
        if (may_need_of(needs, core_str_from_cstr(row->action)) == NULL) return "an argument has an action without a need";
        if (!may_word_fits(core_str_from_cstr(row->argument))) return "an argument has no name";
        if (may_argument_repeats(needs, index)) return "an argument stands twice";
        const char *fault = may_term_empty(&row->term) ? NULL : may_term_fault(needs->areas, &row->term);
        if (fault != NULL) return fault;
    }
    return NULL;
}

static bool may_viewer_repeats(const may_needs *needs, size_t position) {
    for (size_t index = 0; index < position; index++) {
        if (may_same_text(needs->viewer[index], needs->viewer[position])) return true;
    }
    return false;
}

static const char *may_viewer_fault(const may_needs *needs) {
    if (needs->viewer == NULL) return needs->viewer_count == 0 ? NULL : "there is no list for the viewer";
    for (size_t index = 0; index < needs->viewer_count; index++) {
        const may_need *need = may_need_of(needs, core_str_from_cstr(needs->viewer[index]));
        if (need == NULL) return "the viewer has an action without a need";
        if (need->kind != MAY_BASIC || need->writes != 0) return "the viewer has more than a basic look";
        if (may_viewer_repeats(needs, index)) return "the viewer has an action twice";
    }
    return NULL;
}

bool may_needs_sound(const may_needs *needs, const char **problem) {
    const char *fault = needs == NULL ? "there is no table of needs" : may_areas_fault(needs->areas);
    if (fault == NULL) fault = may_parts_fault(needs);
    if (fault == NULL) fault = may_rows_fault(needs);
    if (fault == NULL) fault = may_arguments_fault(needs);
    if (fault == NULL) fault = may_viewer_fault(needs);
    *problem = fault == NULL ? "" : fault;
    return fault == NULL;
}
