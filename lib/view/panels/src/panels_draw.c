#include "lib/base/core/narrow.h"
#include "lib/view/panels/src/panels_internal.h"

static const char own_limit[] = "This panel has more parts or longer texts than it may have, so it is not shown.";
static const char no_room[] = "There is no room left on this page for this panel. Close another one.";

enum { SENTENCE_BYTES = 192, SENTENCE_HEAD = 72 };

_Static_assert(sizeof own_limit + SENTENCE_HEAD <= SENTENCE_BYTES, "the sentence and its id have room");
_Static_assert(sizeof no_room + SENTENCE_HEAD <= SENTENCE_BYTES, "the sentence and its id have room");

typedef struct panels_use {
    size_t bytes;
    size_t components;
    uint32_t drawn;
    bool long_value;
    uint8_t reserved[3];
} panels_use;

static uint32_t draw_row(panels_pen *pen, const panels_row *row, const void *context) {
    uint32_t drawn = 0;
    if (!row->scrolls) {
        panels_wrap(pen);
        drawn++;
    }
    drawn += row->draw(pen, context);
    if (pen->fault == A2UI_VIEW_OK && !pen->begun) pen->fault = A2UI_VIEW_BAD_ARG;
    return drawn;
}

static bool is_full(a2ui_view_rc_t fault) {
    return fault == A2UI_VIEW_CAP_COMPONENTS || fault == A2UI_VIEW_CAP_PROPS || fault == A2UI_VIEW_CAP_DATA || fault == A2UI_VIEW_CAP_TEXT;
}

static a2ui_view_rc_t say(panels_work *work, panels_pen *pen, const char *sentence) {
    size_t first = work->out->comp_count;
    pen->fault = A2UI_VIEW_OK;
    pen->begun = false;
    pen->in_list = false;
    panels_part(pen, "", "Text");
    panels_text(pen, "text", core_str_from_cstr(sentence));
    work->bytes += panels_bytes(work->out, first);
    work->components++;
    work->drawn++;
    return pen->fault;
}

static void measure(const a2ui_view_surface_t *out, const a2ui_view_surface_t *before, panels_use *use) {
    use->components = out->comp_count - before->comp_count;
    use->bytes = panels_bytes(out, before->comp_count);
    use->long_value = panels_has_long_value(out, before->data_count);
}

static bool is_over_own(const panels_work *work, const panels_row *row, const panels_use *use) {
    if (use->long_value || use->components > row->parts_max || use->drawn > row->parts_max) return true;
    return panels_head(work->out->surface_id) + use->bytes > A2UI_MAX_OUTBOUND_LINE;
}

static bool has_room(const panels_work *work, const panels_use *use, uint32_t rest) {
    const a2ui_view_surface_t *out = work->out;
    if (work->components + use->components > PANELS_PARTS_MAX || work->drawn + use->drawn > PANELS_PARTS_MAX) return false;
    if (work->bytes + use->bytes + (size_t)rest * SENTENCE_BYTES > A2UI_MAX_OUTBOUND_LINE) return false;
    return out->caps.prop_cap - out->prop_count >= rest && out->caps.text_cap - out->text_used >= (size_t)rest * SENTENCE_BYTES;
}

static void take_room(panels_work *work, const panels_use *use) {
    work->bytes += use->bytes;
    work->components += core_at_most_u32(use->components, PANELS_PARTS_MAX);
    work->drawn += use->drawn;
}

static a2ui_view_rc_t draw_panel(panels_work *work, const panels_row *row, uint32_t rest) {
    a2ui_view_surface_t before = *work->out;
    panels_pen pen = {.surface = work->out, .scratch = work->scratch, .room = work->room, .panel = row->name};
    panels_use use = {.drawn = draw_row(&pen, row, work->page->context)};
    a2ui_view_rc_t fault = pen.fault;
    const char *sentence = own_limit;
    if (fault != A2UI_VIEW_OK && fault != A2UI_VIEW_OVERFLOW && !is_full(fault)) return fault;
    measure(work->out, &before, &use);
    if (fault != A2UI_VIEW_OVERFLOW && !is_over_own(work, row, &use)) {
        if (fault == A2UI_VIEW_OK && has_room(work, &use, rest)) {
            take_room(work, &use);
            return A2UI_VIEW_OK;
        }
        sentence = no_room;
        work->crowded = true;
    }
    *work->out = before;
    return say(work, &pen, sentence);
}

a2ui_view_rc_t panels_draw_known(panels_work *work) {
    const panels_known *known = &work->room->known;
    a2ui_view_rc_t fault = A2UI_VIEW_OK;
    work->bytes = panels_head(work->out->surface_id) + panels_bytes(work->out, 0);
    for (uint32_t index = 0; index < known->count && fault == A2UI_VIEW_OK; index++) {
        fault = draw_panel(work, &work->page->rows[known->rows[index]], known->count - index - 1);
    }
    return fault;
}
