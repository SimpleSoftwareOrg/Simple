#include "apps/factory/panels/news/news.h"

enum { NEWS_SECOND_MOST = 255 };

enum { NEWS_COMMA_BYTES = sizeof ", " - 1 };

static void news_put(core_buf_t *line, const char *words) {
    core_buf_put_str(line, core_str_from_cstr(words));
}

static core_str_t news_project(const panel_project *project) {
    if (project->number == 0 || project->bytes == 0) return core_str_from_cstr("no project");
    return panel_project_str(project);
}

static core_str_t news_kind(uint8_t kind) {
    static const char *const words[] = {
        [PANEL_ENTRY_READY] = "finished run",
        [PANEL_ENTRY_FAILED] = "failed run",
        [PANEL_ENTRY_STARTED] = "started",
        [PANEL_ENTRY_FINISHED] = "finished",
        [PANEL_ENTRY_PUBLISHED] = "published",
        [PANEL_ENTRY_LANDED] = "on main",
        [PANEL_ENTRY_DISK] = "disk",
        [PANEL_ENTRY_UNFINISHED] = "unfinished run",
    };
    if (kind > PANEL_ENTRY_NOT_SAID && kind <= PANEL_ENTRY_UNFINISHED) return core_str_from_cstr(words[kind]);
    return core_str_from_cstr("something");
}

static void news_when(core_buf_t *line, const news_facts *data, const panel_entry *entry) {
    if (entry->since_s != 0) {
        news_put(line, ", ");
        panel_put_age(line, panel_age_s(&data->head, entry->since_s));
        news_put(line, " ago");
    }
    if (entry->times > 1) {
        news_put(line, ", changed ");
        core_buf_put_u64(line, entry->times);
        news_put(line, " times");
    }
}

static void news_fill(const void *facts, uint32_t index, parts_row *row, core_buf_t *note) {
    const news_facts *data = facts;
    const panel_entry *entry = &data->rows[index];
    core_str_t extra = panel_words_str(&entry->note);
    row->key = entry->key;
    row->title = panel_words_str(&entry->title);
    row->says = panel_says_str(&entry->says);
    row->state = entry->state == PANEL_IS_NEEDS_YOU ? PANEL_IS_UNKNOWN : entry->state;
    core_buf_put_str(note, news_project(&entry->project));
    news_put(note, ", ");
    core_buf_put_str(note, news_kind(entry->kind));
    news_when(note, data, entry);
    if (extra.len > 0 && core_buf_len(note) + NEWS_COMMA_BYTES + extra.len <= NEWS_SECOND_MOST) {
        news_put(note, ", ");
        core_buf_put_str(note, extra);
    }
}

static bool news_says(const news_facts *data) {
    if (data->head.plain) return true;
    for (uint32_t index = 0; index < data->count; index++) {
        if (data->rows[index].says.bytes > 0) return true;
    }
    return false;
}

uint32_t news_draw(panels_pen *pen, const void *facts) {
    const news_facts *data = facts;
    const panel_row *panel;
    parts_rows list;
    uint32_t parts;
    if (data == NULL || !panel_sound(&data->head)) return 0;
    if (data->count > PANEL_LIST_MOST || data->count > data->head.total) return 0;
    panel = panel_find(core_str_from_cstr("news"));
    if (panel == NULL) return 0;
    panels_part(pen, "", "Column");
    panels_children(pen, data->count > 0 ? "head rows more" : "head");
    parts = 1 + parts_head(pen, panel, &data->head);
    if (data->count > 0 || data->head.plain) {
        list = (parts_rows){.facts = data, .fill = news_fill, .open = "open", .count = data->count, .total = data->head.total,
                             .says = news_says(data), .plain = data->head.plain};
        parts += parts_list(pen, &list);
    }
    return parts;
}
