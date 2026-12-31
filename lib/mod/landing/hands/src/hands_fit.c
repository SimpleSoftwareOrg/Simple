#include <stddef.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/landing/hands/src/hands_part.h"

enum { MICROS = 1000000 };

typedef struct fit_list {
    unsigned char *bytes;
    uint32_t used;
} fit_list;

static bool can_be_written(const hands_step *step, const landing_fit_wanted *event, ev_bytes tail) {
    if (event->what == LANDING_FIT_UNDO || event->id_bytes != LANDING_ID_BYTES_LEAST || event->changes > HANDS_STACK) return false;
    if (tail.len != event->changes * sizeof(landing_fit_row)) return false;
    return step->head->time_us >= MICROS;
}

static void fill_rows(hands_scratch *scratch, ev_bytes tail) {
    landorder_fit *fit = &scratch->order.content.fit;
    for (uint32_t index = 0; index < fit->changes; index++) {
        landing_fit_row row;
        memcpy(&row, tail.bytes + index * sizeof row, sizeof row);
        fit->change[index].change = (landorder_number){.change = row.change, .version = row.version};
        fit->change[index].commit = hands_hex(scratch->names[index], row.commit, LANDING_ID_BYTES_LEAST);
    }
}

static void fill_fit(const hands_step *step, const landing_fit_wanted *event, const hands_project *project) {
    hands_scratch *scratch = step->scratch;
    landorder_fit *fit = &scratch->order.content.fit;
    fit->repository = core_str_from_cstr(project->repository);
    fit->make = event->what;
    fit->landing = event->landing;
    fit->undoes = event->takes_back;
    fit->changes = event->changes;
    fit->latest = hands_hex(scratch->from, event->on_commit, LANDING_ID_BYTES_LEAST);
    fit->question = hands_hex(scratch->question, event->question, LANDING_DIGEST_BYTES);
    fit->time = step->head->time_us / MICROS & INT64_MAX;
}

bool hands_write_fit(const hands_step *step, const landing_fit_wanted *event, ev_bytes tail, core_str_t *text) {
    const hands_order *row = hands_find(step->after, step->head->seq);
    const hands_project *project = row == NULL ? NULL : hands_settings(step->view, row->project);
    if (project == NULL || !can_be_written(step, event, tail)) return false;
    memset(&step->scratch->order, 0, sizeof step->scratch->order);
    step->scratch->order.form = LANDORDER_FORM_FIT;
    fill_fit(step, event, project);
    fill_rows(step->scratch, tail);
    return hands_write_order(step->scratch, text);
}

static landing_fitted fitted_of(const hands_order *row, uint32_t place, uint8_t result) {
    landing_fitted event = {.wanted = row->order, .change = row->named[place].change, .version = row->named[place].version,
                            .takes_back = row->takes_back, .on_landing = row->on_landing,
                            .step = core_at_most_u8(place + 1u, HANDS_STACK),
                            .steps = core_at_most_u8(row->count == 0 ? 1u : row->count, HANDS_STACK), .result = result,
                            .id_bytes = row->id_bytes, .tree_kind = LANDING_TREE_GIT};
    return event;
}

static void say_alone(const hands_step *step, const hands_order *row, uint8_t result) {
    landing_fitted event = fitted_of(row, 0, result);
    hands_say_fitted(step, &event, (ev_bytes){0});
}

void hands_fit_not_known(const hands_step *step, const hands_order *row) {
    say_alone(step, row, LANDING_FITTED_NOT_KNOWN);
}

void hands_fit_too_late(const hands_step *step, const hands_late *late) {
    hands_order *row = &step->scratch->told;
    *row = (hands_order){.order = late->order, .on_landing = late->on_landing, .takes_back = late->takes_back, .id_bytes = late->id_bytes,
                         .count = late->count, .named = {late->named}};
    hands_fit_not_known(step, row);
}

static bool put_name(fit_list *list, core_str_t name) {
    uint32_t added = 0;
    if (name.len >= LANDING_PATHS_BYTES_MOST - list->used || !core_narrow_u32(name.len, &added)) return false;
    if (name.len != 0) memcpy(list->bytes + list->used, name.ptr, name.len);
    list->used += added;
    list->bytes[list->used] = 0;
    list->used++;
    return true;
}

static uint32_t put_no_name(unsigned char *bytes) {
    bytes[0] = 0;
    return 1;
}

static uint32_t put_folders(const landorder_step *from, unsigned char *bytes) {
    fit_list list = {.bytes = bytes};
    for (uint32_t index = 0; index < from->folders; index++) {
        core_str_t name = from->folder[index].folder;
        bool whole = core_str_eq(name, core_str_from_cstr("."));
        if (put_name(&list, whole ? (core_str_t){0} : name)) continue;
        return put_no_name(bytes);
    }
    return list.used;
}

static void put_paths(const landorder_fitted *said, fit_list *list, landing_fitted *event) {
    uint32_t named = 0;
    for (uint32_t index = 0; index < said->paths; index++) {
        if (put_name(list, said->path[index].path)) named++;
    }
    uint32_t more = said->found > named ? said->found - named : 0;
    if (named == 0 && said->found != 0) list->used = put_no_name(list->bytes);
    event->paths_bytes = core_at_most_u16(list->used, LANDING_PATHS_BYTES_MOST);
    event->more_paths = core_at_most_u16(more, UINT16_MAX);
}

static bool is_ahead(const hands_order *row, const landorder_fitted *said) {
    for (uint32_t index = 0; index + 1 < said->steps; index++) {
        if (row->named[index].change == said->with.change && row->named[index].version == said->with.version) return true;
    }
    return false;
}

static bool trees_stand(const hands_order *row, const landorder_fitted *said) {
    bool fits = said->result == LANDORDER_FITTED_FITS;
    for (uint32_t index = 0; index < said->steps; index++) {
        uint8_t tree[LANDING_DIGEST_BYTES];
        uint8_t made[LANDING_DIGEST_BYTES];
        bool stands = fits || index + 1 < said->steps;
        if (!hands_id(said->step[index].tree, tree) || !hands_id(said->step[index].made, made)) return false;
        if (hands_is_set(tree) != stands || hands_is_set(made) != (stands && row->what == LANDING_FIT_COMMITS)) return false;
    }
    return true;
}

static uint8_t result_of_steps(const hands_order *row, const landorder_fitted *said) {
    bool conflict = said->found != 0;
    if (said->result == LANDORDER_FITTED_FITS && said->steps == row->count) return LANDING_FITTED_FITS;
    if (said->result == LANDORDER_FITTED_MAKE_AGAIN) return LANDING_FITTED_MAKE_AGAIN;
    if (said->result == LANDORDER_FITTED_CONFLICT_WITH_LATEST && conflict) return LANDING_FITTED_NOT_LATEST;
    if (said->result == LANDORDER_FITTED_CONFLICT_WITH_CHANGE && conflict && is_ahead(row, said)) return LANDING_FITTED_NOT_AHEAD;
    return 0;
}

static uint8_t who_is_not_here(const hands_order *row, const landorder_fitted *said) {
    if (said->steps != 0) return 0;
    if (core_str_eq(said->why, core_str_from_cstr("latest commit missing"))) return LANDING_FITTED_LATEST_NOT_HERE;
    return row->count == 1 && core_str_eq(said->why, core_str_from_cstr("change commit missing")) ? LANDING_FITTED_NOT_HERE : 0;
}

static uint8_t result_of(const hands_order *row, const landorder_fitted *said) {
    if (said->result == LANDORDER_FITTED_NOT_HERE) return who_is_not_here(row, said);
    bool some = said->steps != 0 && said->steps <= row->count;
    return some && trees_stand(row, said) ? result_of_steps(row, said) : 0;
}

static bool step_enums_valid(const landorder_fitted *said) {
    for (uint32_t place = 0; place < said->steps; place++) {
        const landorder_step *from = &said->step[place];
        if (from->layout < LANDORDER_LAYOUT_NOT_KNOWN || from->layout > LANDORDER_LAYOUT_YES) return false;
        if (from->protected < LANDORDER_PROTECTED_NOT_KNOWN || from->protected > LANDORDER_PROTECTED_JUDGE_ALONE) return false;
    }
    return true;
}

static void say_step(const hands_step *step, const landorder_fitted *said, landing_fitted *event, uint32_t place) {
    const landorder_step *from = &said->step[place];
    fit_list list = {.bytes = step->scratch->tail};
    event->layout = core_at_most_u8(from->layout - 1u, LANDORDER_LAYOUT_YES - 1u);
    event->protected = core_at_most_u8(from->protected - 1u, LANDORDER_PROTECTED_JUDGE_ALONE - 1u);
    if (event->result != LANDING_FITTED_FITS) put_paths(said, &list, event);
    if (event->result == LANDING_FITTED_NOT_AHEAD) {
        event->other_change = said->with.change;
        event->other_version = said->with.version;
    }
    event->folders_bytes = core_at_most_u16(put_folders(from, list.bytes + list.used), LANDING_PATHS_BYTES_MOST);
    hands_say_fitted(step, event, (ev_bytes){.bytes = list.bytes, .len = list.used + event->folders_bytes});
}

bool hands_tell_fitted(const hands_step *step, const hands_order *row, const landorder_fitted *said) {
    hands_order *order = &step->scratch->told;
    uint8_t result = result_of(row, said);
    if (result == 0) return false;
    if (said->steps == 0) {
        say_alone(step, row, result);
        return true;
    }
    if (!step_enums_valid(said)) return false;
    *order = *row;
    for (uint32_t place = 0; place < said->steps; place++) {
        landing_fitted event = fitted_of(order, place, place + 1 == said->steps ? result : LANDING_FITTED_FITS);
        if (!hands_id(said->step[place].tree, event.tree) || !hands_id(said->step[place].made, event.commit)) return false;
        say_step(step, said, &event, place);
    }
    return true;
}
