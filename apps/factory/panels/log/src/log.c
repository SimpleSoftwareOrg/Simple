#include "apps/factory/panels/log/log.h"
#include "lib/base/core/narrow.h"

#include <string.h>

enum { LOG_CHILDREN_ROOM = 48, LOG_OLDER_ROOM = 64, LOG_RAW_DIGITS = 16, LOG_GROUP = 3, LOG_ABOUT_PARTS = 3 };

static const uint64_t log_key_mask = UINT64_C(0x7FFFFFFFFFFFFFFF);
static const char log_catalog[] = "\"io.github.simplesoftwareorg.jui.log.v1\"";

static uint32_t log_count_lines(const char *text, uint32_t bytes) {
    uint32_t count = 0;
    uint32_t offset = 0;
    while (offset < bytes) {
        const char *end = memchr(text + offset, '\n', bytes - offset);
        count++;
        if (end == NULL) break;
        offset = core_at_most_u32((size_t)(end - text) + 1u, bytes);
    }
    return count;
}

static bool log_sound(const log_facts *facts) {
    if (facts == NULL || !panel_sound(&facts->head)) return false;
    if (facts->text_bytes > PANEL_LOG_MOST) return false;
    if (log_count_lines(facts->text, facts->text_bytes) != facts->lines) return false;
    return (uint64_t)facts->older + facts->lines == facts->head.total;
}

static uint64_t log_key_of(uint64_t run) {
    return run & log_key_mask;
}

bool log_lines(const log_facts *facts, viewlog_text *lines) {
    uint64_t key;
    if (lines == NULL || !log_sound(facts) || facts->lines == 0u) return false;
    key = log_key_of(facts->run);
    if (key == 0u) return false;
    *lines = (viewlog_text){.key = key,
                            .first = facts->older,
                            .end = (uint64_t)facts->older + facts->lines,
                            .text = facts->text,
                            .bytes = facts->text_bytes,
                            .plain = false};
    return true;
}

static void log_put(core_buf_t *line, const char *words) {
    core_buf_put_str(line, core_str_from_cstr(words));
}

static void log_put_commas(core_buf_t *line, uint32_t number) {
    char raw[LOG_RAW_DIGITS];
    core_buf_t digits;
    core_str_t text;
    if (!core_buf_init(&digits, raw, sizeof raw)) return;
    core_buf_put_u64(&digits, number);
    text = core_buf_str(&digits);
    for (size_t index = 0; index < text.len; index++) {
        size_t left = text.len - index;
        if (index > 0u && left % LOG_GROUP == 0u) core_buf_put_char(line, ',');
        core_buf_put_char(line, text.ptr[index]);
    }
}

static uint32_t log_draw_about(panels_pen *pen, const log_facts *facts) {
    const parts_look *look = parts_look_of(facts->state);
    core_str_t title = panel_words_str(&facts->title);
    if (title.len == 0u) title = core_str_from_cstr("No title");
    panels_part(pen, "about", "Row");
    panels_children(pen, "about_title about_state");
    panels_text(pen, "justify", core_str_from_cstr("spaceBetween"));
    panels_part(pen, "about_title", "Text");
    panels_text(pen, "text", title);
    panels_prop(pen, "juiVerbatim", "true");
    panels_prop(pen, "juiStrong", "true");
    panels_part(pen, "about_state", "Text");
    panels_text(pen, "text", core_str_from_cstr(look->word));
    panels_prop(pen, "juiVerbatim", "true");
    if (look->tone[0] != '\0') panels_text(pen, "juiTone", core_str_from_cstr(look->tone));
    return LOG_ABOUT_PARTS;
}

static uint32_t log_draw_older(panels_pen *pen, uint32_t older) {
    char bytes[LOG_OLDER_ROOM];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return 0u;
    log_put_commas(&line, older);
    log_put(&line, older == 1u ? " older line is not shown" : " older lines are not shown");
    panels_part(pen, "older", "Text");
    panels_text(pen, "text", core_buf_str(&line));
    panels_text(pen, "variant", core_str_from_cstr("caption"));
    panels_prop(pen, "juiVerbatim", "true");
    return 1u;
}

static uint32_t log_draw_view(panels_pen *pen) {
    panels_part(pen, "view", "LogView");
    panels_prop(pen, "@catalogId", log_catalog);
    panels_text(pen, "label", core_str_from_cstr("Log"));
    panels_prop(pen, "weight", "1");
    panels_prop(pen, "maxLines", "40");
    panels_prop(pen, "followTail", "true");
    panels_prop(pen, "diff", "false");
    return 1u;
}

static uint32_t log_draw_full(panels_pen *pen, const panel_row *panel, const log_facts *facts) {
    char children[LOG_CHILDREN_ROOM];
    core_buf_t line;
    bool has_older = facts->older > 0u;
    uint32_t parts;
    if (!core_buf_init(&line, children, sizeof children)) return 0u;
    log_put(&line, has_older ? "head about older view" : "head about view");
    panels_part(pen, "", "Column");
    panels_children(pen, core_buf_cstr(&line));
    parts = 1u + parts_head(pen, panel, &facts->head);
    parts += log_draw_about(pen, facts);
    if (has_older) parts += log_draw_older(pen, facts->older);
    parts += log_draw_view(pen);
    return parts;
}

uint32_t log_draw(panels_pen *pen, const void *facts) {
    const log_facts *data = facts;
    const panel_row *panel;
    if (pen == NULL || !log_sound(data)) return 0u;
    panel = panel_find(core_str_from_cstr("log"));
    if (panel == NULL) return 0u;
    if (data->lines == 0u) {
        panels_part(pen, "", "Column");
        panels_children(pen, "head");
        return 1u + parts_head(pen, panel, &data->head);
    }
    return log_draw_full(pen, panel, data);
}
