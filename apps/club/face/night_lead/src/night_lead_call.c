#include "apps/club/face/night_lead/src/night_lead_internal.h"

void night_lead_call_emit_row(night_lead_call_plan *plan, const night_lead_bufs *bufs) {
    core_str_t title = core_str_from_cstr(bufs->name);
    core_str_t first = core_str_from_cstr(bufs->first);
    core_str_t second = core_str_from_cstr(bufs->second);
    rows_begin(plan->builder, plan->cols->shape);
    if (title.len > 0) rows_text_data(plan->builder, plan->cols->title_key, title);
    if (first.len > 0) rows_text_data(plan->builder, plan->cols->first_key, first);
    if (second.len > 0) rows_text_data(plan->builder, plan->cols->second_key, second);
}

void night_lead_call_fill_skip(night_lead_call_plan *plan, uint8_t event_index) {
    night_lead_skip *skip = plan->skip;
    *skip = (night_lead_skip){.active = true};
    if (plan->source->cal_state == NIGHT_LEAD_STATE_READ && plan->counts.shown == 0u) {
        skip->omit_calm = true;
    }
    if (event_index != LEAD_NO_EVENT &&
        night_lead_build_read_id(plan->source, event_index, skip->event_id_buf, &skip->event_id)) {
        skip->has_event = true;
        skip->event_running = event_index < plan->counts.running;
    }
    if (plan->pick.has_row && plan->pick.event_index != LEAD_NO_EVENT) {
        skip->shift_id = rows_data_text(plan->source->shift_data, plan->pick.place,
                                        core_str_from_cstr("id"), skip->shift_id_buf);
        skip->has_shift = skip->shift_id.len > 0;
    }
}

bool night_lead_call_run(night_lead_call_plan *plan) {
    char name[LEAD_NAME_BYTES];
    night_lead_bufs bufs = {.name = name};
    return night_lead_call_with_first(plan, &bufs);
}

bool night_lead_emit(rows *builder, const night_lead_source *source, const night_lead_cols *cols,
                     night_lead_skip *skip) {
    night_lead_call_plan plan = {.source = source, .cols = cols, .skip = skip, .builder = builder};
    if (skip != NULL) *skip = (night_lead_skip){0};
    if (builder == NULL || source == NULL || cols == NULL || skip == NULL) return false;
    night_lead_build_count(source, &plan.counts);
    night_lead_build_pick_shift(source, &plan.counts, &plan.pick);
    if (!night_lead_call_run(&plan)) {
        *skip = (night_lead_skip){0};
        return false;
    }
    return true;
}
