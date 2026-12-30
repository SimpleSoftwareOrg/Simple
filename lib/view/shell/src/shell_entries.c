#include "lib/view/shell/src/shell_internal.h"

enum { ENTRIES_ID_MAX = 40 };

static const char entries_nav[] = "\"io.github.simplesoftwareorg.jui.nav.v1\"";
static const char entries_overlay[] = "\"io.github.simplesoftwareorg.jui.overlay.v1\"";

typedef struct entries_span {
    shell_place place;
    uint32_t first;
    uint32_t count;
} entries_span;

static uint32_t entries_of(const shell_page *page, shell_place place) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < page->entry_count; index++) count += page->entries[index].place == place ? 1 : 0;
    return count;
}

bool shell_entries_sound(const shell_page *page) {
    if (page->entry_count > SHELL_ENTRIES_MAX + SHELL_FOOT_MAX) return false;
    for (uint32_t index = 0; index < page->entry_count; index++) {
        const shell_entry *entry = &page->entries[index];
        if (!shell_is_key(shell_str(entry->name)) || entry->icon == NULL) return false;
        for (uint32_t other = 0; other < index; other++) {
            if (shell_is(shell_str(entry->name), page->entries[other].name)) return false;
        }
    }
    return entries_of(page, SHELL_ALL) <= SHELL_ENTRIES_MAX && entries_of(page, SHELL_FOOT) <= SHELL_FOOT_MAX;
}

static bool entries_in(const shell_page *page, const entries_span *span, uint32_t index) {
    uint32_t place = 0;
    if (page->entries[index].place != span->place) return false;
    for (uint32_t before = 0; before < index; before++) place += page->entries[before].place == span->place ? 1 : 0;
    return place >= span->first && place - span->first < span->count;
}

static core_str_t entries_label(core_buf_t *label, char *room, const char *name) {
    if (!core_buf_init(label, room, ENTRIES_ID_MAX)) return (core_str_t){0};
    core_buf_put_str(label, shell_str("ShellTo_"));
    core_buf_put_str(label, shell_str(name));
    return core_buf_str(label);
}

static void entries_names(json_writer_t *writer, const shell_page *page, const entries_span *span) {
    for (uint32_t index = 0; index < page->entry_count; index++) {
        char room[ENTRIES_ID_MAX];
        core_buf_t label;
        if (entries_in(page, span, index)) json_w_string(writer, entries_label(&label, room, page->entries[index].name));
    }
}

static void entries_number(core_buf_t *words, uint32_t count) {
    core_buf_put_u64(words, count < SHELL_COUNT_MAX ? count : SHELL_COUNT_MAX);
    if (count > SHELL_COUNT_MAX) core_buf_put_char(words, '+');
}

static void entries_add(core_buf_t *words, uint32_t count, const char *text) {
    if (count == 0) return;
    core_buf_put_str(words, shell_str(", "));
    entries_number(words, count);
    core_buf_put_str(words, shell_str(text));
}

static void entries_spoken(const shell_entry *entry, core_buf_t *words) {
    shell_put_clean(words, entry->label, SHELL_LABEL_MAX);
    entries_add(words, entry->broken, " broken");
    entries_add(words, entry->warned, " to look at");
    entries_add(words, entry->count, "");
}

static void entries_badge(const shell_entry *entry, core_buf_t *words) {
    uint32_t trouble = entry->broken > 0 ? entry->broken : entry->warned;
    if (trouble > 0) core_buf_put_str(words, shell_str(entry->broken > 0 ? "! " : "? "));
    if (trouble > 0) entries_number(words, trouble);
    else if (entry->count > 0) entries_number(words, entry->count);
}

typedef enum { ENTRIES_LABEL = 0, ENTRIES_SPOKEN, ENTRIES_BADGE } entries_text_kind;

static void entries_label_words(const shell_entry *entry, core_buf_t *words) {
    shell_put_clean(words, entry->label, SHELL_LABEL_MAX);
}

static void entries_words(shell_pen *pen, const char *key, const shell_entry *entry, entries_text_kind kind) {
    core_buf_t words;
    if (!core_buf_init(&words, pen->page->sheet->words, SHELL_LINE_BYTES)) return;
    if (kind == ENTRIES_BADGE) entries_badge(entry, &words);
    else if (kind == ENTRIES_SPOKEN) entries_spoken(entry, &words);
    else entries_label_words(entry, &words);
    if (core_buf_len(&words) == 0) return;
    if (pen->fault == A2UI_VIEW_OK) pen->fault = a2ui_view_prop_str(pen->out, pen->scratch, shell_str(key), core_buf_str(&words));
}

static void entries_action(shell_pen *pen, const shell_entry *entry) {
    json_writer_t *writer = shell_open_json(pen);
    json_w_begin_object(writer);
    json_w_key(writer, shell_str("event"));
    json_w_begin_object(writer);
    json_w_key(writer, shell_str("name"));
    json_w_string(writer, shell_str("shell.entry"));
    json_w_key(writer, shell_str("context"));
    json_w_begin_object(writer);
    json_w_key(writer, shell_str("name"));
    json_w_string(writer, shell_str(entry->name));
    json_w_end_object(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
}

static void entries_say(shell_pen *pen, const shell_entry *entry) {
    core_buf_t words;
    json_writer_t *writer = shell_open_json(pen);
    if (!core_buf_init(&words, pen->page->sheet->words, SHELL_LINE_BYTES)) return;
    entries_spoken(entry, &words);
    json_w_begin_object(writer);
    json_w_key(writer, shell_str("label"));
    json_w_string(writer, core_buf_str(&words));
    json_w_end_object(writer);
    shell_prop(pen, "@accessibility", shell_close_json(pen));
}

static void entries_draw_one(shell_pen *pen, const shell_entry *entry, bool in_menu) {
    char room[ENTRIES_ID_MAX];
    core_buf_t label;
    shell_begin_part(pen, entries_label(&label, room, entry->name), in_menu ? "MenuItem" : "NavItem");
    shell_prop(pen, "@catalogId", shell_str(in_menu ? entries_overlay : entries_nav));
    entries_words(pen, "label", entry, in_menu ? ENTRIES_SPOKEN : ENTRIES_LABEL);
    if (pen->fault == A2UI_VIEW_OK) pen->fault = a2ui_view_prop_str(pen->out, pen->scratch, shell_str("icon"), shell_str(entry->icon));
    if (!in_menu) {
        shell_prop(pen, "route", shell_str("\"\""));
        entries_words(pen, "badge", entry, ENTRIES_BADGE);
        entries_say(pen, entry);
    }
    entries_action(pen, entry);
    shell_prop(pen, "action", shell_close_json(pen));
}

static void entries_draw_span(shell_pen *pen, const entries_span *span, bool in_menu) {
    for (uint32_t index = 0; index < pen->page->entry_count; index++) {
        if (entries_in(pen->page, span, index)) entries_draw_one(pen, &pen->page->entries[index], in_menu);
    }
}

static void entries_bar(shell_pen *pen, const char *label, const char *type, const entries_span *span) {
    json_writer_t *writer;
    shell_begin_part(pen, shell_str(label), type);
    shell_prop(pen, "@catalogId", shell_str(entries_nav));
    writer = shell_open_json(pen);
    json_w_begin_array(writer);
    entries_names(writer, pen->page, span);
    json_w_end_array(writer);
    shell_prop(pen, "children", shell_close_json(pen));
}

static void entries_menu(shell_pen *pen, const entries_span *rest, const entries_span *foot) {
    json_writer_t *writer;
    shell_begin_part(pen, shell_str("ShellMore"), "Menu");
    shell_prop(pen, "@catalogId", shell_str(entries_overlay));
    shell_prop(pen, "placement", shell_str("\"above\""));
    writer = shell_open_json(pen);
    json_w_begin_array(writer);
    json_w_string(writer, shell_str("ShellMoreButton"));
    entries_names(writer, pen->page, rest);
    entries_names(writer, pen->page, foot);
    json_w_end_array(writer);
    shell_prop(pen, "children", shell_close_json(pen));
}

static void entries_draw_low(shell_pen *pen, const entries_span *foot) {
    const entries_span first = {.place = SHELL_ALL, .count = SHELL_LOW_ENTRIES};
    const entries_span rest = {.place = SHELL_ALL, .first = SHELL_LOW_ENTRIES, .count = SHELL_ENTRIES_MAX};
    shell_begin_part(pen, shell_str("ShellLow"), "Row");
    shell_prop(pen, "align", shell_str("\"center\""));
    shell_prop(pen, "children", shell_str("[\"ShellBar\",\"ShellMore\"]"));
    entries_bar(pen, "ShellBar", "NavBar", &first);
    shell_prop(pen, "weight", shell_str("1"));
    entries_menu(pen, &rest, foot);
    entries_draw_span(pen, &first, false);
    entries_draw_span(pen, &rest, true);
    entries_draw_span(pen, foot, true);
}

void shell_draw_entries(shell_pen *pen) {
    const entries_span all = {.place = SHELL_ALL, .count = SHELL_ENTRIES_MAX};
    const entries_span foot = {.place = SHELL_FOOT, .count = SHELL_FOOT_MAX};
    if (pen->page->phone) {
        entries_draw_low(pen, &foot);
        return;
    }
    entries_bar(pen, "ShellRail", "NavigationRail", &all);
    shell_prop(pen, "weight", shell_str("1"));
    entries_bar(pen, "ShellRailFoot", "NavigationRail", &foot);
    entries_draw_span(pen, &all, false);
    entries_draw_span(pen, &foot, false);
}

void shell_more_words(const shell_page *page, core_buf_t *words) {
    const entries_span first = {.place = SHELL_ALL, .count = SHELL_LOW_ENTRIES};
    uint32_t broken = 0;
    uint32_t warned = 0;
    for (uint32_t index = 0; index < page->entry_count; index++) {
        if (entries_in(page, &first, index)) continue;
        broken += page->entries[index].broken > 0 ? 1 : 0;
        warned += page->entries[index].warned > 0 ? 1 : 0;
    }
    core_buf_put_str(words, shell_str("More"));
    entries_add(words, broken, " broken");
    if (broken == 0) entries_add(words, warned, " to look at");
}
