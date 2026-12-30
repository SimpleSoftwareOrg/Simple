#include "lib/view/shell/src/shell_internal.h"

static const char draw_desk[] = "[\"ShellAlarm\",\"ShellMiddle\",\"ShellFoot\"]";
static const char draw_phone[] = "[\"ShellAlarm\",\"ShellWork\",\"ShellFoot\",\"ShellLow\"]";

void shell_begin_part(shell_pen *pen, core_str_t label, const char *type) {
    if (pen->fault == A2UI_VIEW_OK) pen->fault = a2ui_view_begin_component(pen->out, label, shell_str(type));
}

void shell_prop(shell_pen *pen, const char *key, core_str_t json) {
    if (pen->fault == A2UI_VIEW_OK) pen->fault = a2ui_view_prop_json(pen->out, pen->scratch, shell_str(key), json);
}

json_writer_t *shell_open_json(shell_pen *pen) {
    char *json = pen->page->sheet->json;
    if (!core_buf_init(&pen->json, json, SHELL_JSON_BYTES) || !json_w_init(&pen->writer, &pen->json)) pen->fault = A2UI_VIEW_OVERFLOW;
    return &pen->writer;
}

core_str_t shell_close_json(shell_pen *pen) {
    if (pen->fault == A2UI_VIEW_OK && !json_w_done(&pen->writer)) pen->fault = A2UI_VIEW_OVERFLOW;
    return core_buf_str(&pen->json);
}

void shell_set_data(shell_pen *pen, const char *path) {
    core_str_t json = shell_close_json(pen);
    if (pen->fault == A2UI_VIEW_OK) pen->fault = a2ui_view_set_data_json(pen->out, pen->scratch, shell_str(path), json);
}

static bool draw_belongs(const shell_part *part, bool phone) {
    return part->form == SHELL_ANY || (part->form == SHELL_PHONE) == phone;
}

static a2ui_view_rc_t draw_around(const void *context, a2ui_view_surface_t *out, a2ui_view_scratch_t *scratch) {
    shell_pen pen = {.page = context, .out = out, .scratch = scratch};
    const char *label = "";
    for (size_t index = 0;; index++) {
        const shell_part *part = shell_part_at(index);
        if (part == NULL) break;
        if (!draw_belongs(part, pen.page->phone)) continue;
        if (!shell_is(shell_str(label), part->label)) shell_begin_part(&pen, shell_str(part->label), part->type);
        label = part->label;
        shell_prop(&pen, part->key, shell_str(part->json));
    }
    shell_draw_entries(&pen);
    shell_draw_data(&pen);
    return pen.fault;
}

static bool draw_sound(const shell_page *page) {
    if (!shell_entries_sound(page) || page->figure_count > SHELL_FIGURES_MAX || page->source_count > SHELL_SOURCES_MAX) return false;
    if (page->main.len == 0 || page->screens->open >= page->screens->count || page->screens->count > SHELL_SCREENS_MAX) return false;
    for (uint32_t index = 0; index < page->figure_count; index++) {
        if (!shell_is_key(shell_str(page->figures[index].name))) return false;
    }
    return true;
}

a2ui_view_rc_t shell_draw(const shell_page *page, a2ui_view_surface_t *out, a2ui_view_scratch_t *scratch) {
    const panels_frame frame = {.children = page->phone ? draw_phone : draw_desk, .draw = draw_around, .context = page, .parts = SHELL_PARTS_MAX};
    panels_page panels = *page->panels;
    if (!draw_sound(page)) {
        a2ui_view_reset(out);
        return A2UI_VIEW_BAD_ARG;
    }
    panels.frame = &frame;
    panels.layout = layouthistory_text(&page->screens->rows[page->screens->open].history);
    panels.standard = shell_str(page->screens->rows[page->screens->open].history.standard);
    panels.revision = page->screens->revision;
    return panels_render(&panels, out, scratch);
}
