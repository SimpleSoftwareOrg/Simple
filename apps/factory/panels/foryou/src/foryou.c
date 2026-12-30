#include "apps/factory/panels/foryou/foryou.h"

enum { FORYOU_SECOND_MOST = 255 };

enum { FORYOU_COMMA_BYTES = sizeof ", " - 1 };

static void foryou_put(core_buf_t *line, const char *words) {
    core_buf_put_str(line, core_str_from_cstr(words));
}

static core_str_t foryou_project(const panel_project *project) {
    if (project->number == 0 || project->bytes == 0) return core_str_from_cstr("no project");
    return panel_project_str(project);
}

static core_str_t foryou_kind(uint8_t kind) {
    static const char *const words[] = {
        [PANEL_ENTRY_READY] = "finished run",
        [PANEL_ENTRY_FAILED] = "failed run",
        [PANEL_ENTRY_STARTED] = "started",
        [PANEL_ENTRY_FINISHED] = "finished",
        [PANEL_ENTRY_PUBLISHED] = "published",
        [PANEL_ENTRY_LANDED] = "landed",
        [PANEL_ENTRY_DISK] = "disk",
        [PANEL_ENTRY_UNFINISHED] = "unfinished run",
    };
    if (kind > PANEL_ENTRY_NOT_SAID && kind <= PANEL_ENTRY_UNFINISHED) return core_str_from_cstr(words[kind]);
    return core_str_from_cstr("something");
}

static void foryou_counts(core_buf_t *line, const panel_entry *entry) {
    if (entry->times > 1) {
        foryou_put(line, ", changed ");
        core_buf_put_u64(line, entry->times);
        foryou_put(line, " times");
    }
    if (entry->waits > 0) {
        foryou_put(line, ", ");
        core_buf_put_u64(line, entry->waits);
        foryou_put(line, entry->waits == 1 ? " piece of work waits for it" : " pieces of work wait for it");
    }
}

static void foryou_extra(core_buf_t *note, core_str_t extra) {
    if (extra.len == 0 || core_buf_len(note) + FORYOU_COMMA_BYTES + extra.len > FORYOU_SECOND_MOST) return;
    foryou_put(note, ", ");
    core_buf_put_str(note, extra);
}

static void foryou_fill(const void *facts, uint32_t index, parts_row *row, core_buf_t *note) {
    const foryou_facts *data = facts;
    const panel_entry *entry = &data->rows[index];
    row->key = entry->key;
    row->title = panel_words_str(&entry->title);
    row->says = panel_says_str(&entry->says);
    row->state = entry->state;
    core_buf_put_str(note, foryou_project(&entry->project));
    foryou_put(note, ", ");
    core_buf_put_str(note, foryou_kind(entry->kind));
    if (entry->since_s != 0) {
        foryou_put(note, ", waits ");
        panel_put_age(note, panel_age_s(&data->head, entry->since_s));
    }
    foryou_counts(note, entry);
    foryou_extra(note, panel_words_str(&entry->note));
}

static bool foryou_says(const foryou_facts *data) {
    if (data->head.plain) return true;
    for (uint32_t index = 0; index < data->count; index++) {
        if (data->rows[index].says.bytes > 0) return true;
    }
    return false;
}

uint32_t foryou_draw(panels_pen *pen, const void *facts) {
    const foryou_facts *data = facts;
    const panel_row *panel;
    parts_rows list;
    uint32_t parts;
    if (data == NULL || !panel_sound(&data->head)) return 0;
    if (data->count > PANEL_LIST_MOST || data->count > data->head.total) return 0;
    panel = panel_find(core_str_from_cstr("foryou"));
    if (panel == NULL) return 0;
    panels_part(pen, "", "Column");
    panels_children(pen, data->count > 0 ? "head rows more" : "head");
    parts = 1 + parts_head(pen, panel, &data->head);
    if (data->count > 0 || data->head.plain) {
        list = (parts_rows){.facts = data, .fill = foryou_fill, .open = "open", .count = data->count, .total = data->head.total,
                             .says = foryou_says(data), .plain = data->head.plain};
        parts += parts_list(pen, &list);
    }
    return parts;
}
