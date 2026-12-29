#include "lib/view/screenframe/src/screenframe_work.h"

screenframe_state frame_state(const screenframe_source *source) {
    size_t rows = json_type(source->rows) == JSON_ARRAY ? json_len(source->rows) : 0;
    if (source->state == SCREENFRAME_DENIED) return SCREENFRAME_DENIED;
    if (source->state == SCREENFRAME_ROWS && rows > 0 && rows <= SCREENDOC_ROWS_MAX) return SCREENFRAME_ROWS;
    if (source->state == SCREENFRAME_NONE && rows == 0 && source->before == 0 && !source->cut) return SCREENFRAME_NONE;
    return SCREENFRAME_FAILED;
}

bool frame_asks_may(const screendoc *doc, core_str_t source) {
    for (uint32_t index = 0; index < doc->part_count; index++) {
        core_str_t path = frame_key(json_obj_get(doc->parts[index].value, core_str_from_cstr("children")), "path");
        if (path.len == 0 || path.ptr[0] != '/') continue;
        const core_str_halves_t halves = core_str_halve((core_str_t){.ptr = path.ptr + 1, .len = path.len - 1}, core_str_from_cstr("/"));
        const core_str_t name = halves.head;
        const core_str_t list = halves.tail;
        if (core_str_eq(name, source) && core_str_eq(list, core_str_from_cstr("may"))) return true;
    }
    return false;
}

static bool state_all(const screenframe_page *page, bool calm_too) {
    for (uint32_t index = 0; index < page->source_count; index++) {
        screenframe_state state = frame_state(&page->sources[index]);
        if (state != SCREENFRAME_DENIED && !(calm_too && state == SCREENFRAME_NONE)) return false;
    }
    return page->source_count > 0;
}

bool frame_all_denied(const screenframe_page *page) {
    return state_all(page, false);
}

bool frame_alerts_unsure(const screenframe_page *page) {
    if (page->alerts.state == SCREENFRAME_DENIED || page->alerts.state == SCREENFRAME_ROWS) return false;
    return page->alerts.state != SCREENFRAME_NONE || page->alerts.open > 0;
}

bool frame_nothing(const screenframe_page *page) {
    if (page->alerts.state == SCREENFRAME_ROWS && page->alerts.open > 0) return false;
    return !page->trying && !frame_all_denied(page) && !frame_alerts_unsure(page) && state_all(page, true);
}

static bool state_denied_here(const screenframe_page *page, uint32_t index) {
    if (frame_state(&page->sources[index]) != SCREENFRAME_DENIED) return false;
    return page->closed.len > 0 || frame_all_denied(page) || !frame_asks_may(page->doc, page->doc->sources[index].name);
}

bool frame_says_denied(const screenframe_page *page, uint32_t index) {
    const screenframe_source *source = &page->sources[index];
    if (!state_denied_here(page, index)) return false;
    for (uint32_t before = 0; before < index; before++) {
        if (core_str_eq(page->sources[before].area, source->area) && state_denied_here(page, before)) return false;
    }
    return true;
}

bool frame_says_failed(const screenframe_page *page, uint32_t index) {
    const screenframe_source *source = &page->sources[index];
    if (frame_state(source) != SCREENFRAME_FAILED) return false;
    for (uint32_t before = 0; before < index; before++) {
        if (core_str_eq(page->sources[before].name, source->name) && frame_state(&page->sources[before]) == SCREENFRAME_FAILED) return false;
    }
    return true;
}

static const json_value_t *state_row(const frame_work *work, uint32_t source, uint32_t row) {
    const json_value_t *lists = json_obj_get(work->data, work->page->doc->sources[source].name);
    return json_at(json_obj_get(lists, core_str_from_cstr("rows")), row);
}

static bool state_seen(const frame_work *work, const uint64_t *found, uint32_t until, core_str_t alert) {
    for (uint32_t place = 0; place < until; place++) {
        uint32_t source = place / SCREENDOC_ROWS_MAX;
        uint32_t row = place % SCREENDOC_ROWS_MAX;
        if ((found[source] >> row & 1) == 1 && core_str_eq(frame_key(state_row(work, source, row), "id"), alert)) return true;
    }
    return false;
}

uint32_t frame_alerts_missing(frame_work *work) {
    const screenframe_page *page = work->page;
    uint64_t found[SCREENDOC_SOURCES_MAX];
    uint32_t seen = 0;
    if (page->alerts.state != SCREENFRAME_ROWS) return 0;
    screendoc_found(page->doc, &work->feed, page->alerts.read, found);
    for (uint32_t place = 0; place < page->source_count * SCREENDOC_ROWS_MAX; place++) {
        uint32_t source = place / SCREENDOC_ROWS_MAX;
        uint32_t row = place % SCREENDOC_ROWS_MAX;
        if ((found[source] >> row & 1) == 0) continue;
        core_str_t alert = frame_key(state_row(work, source, row), "id");
        if (alert.len > 0 && !state_seen(work, found, place, alert)) seen++;
    }
    return seen < page->alerts.open ? page->alerts.open - seen : 0;
}
