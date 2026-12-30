#include "apps/factory/panels/decision/src/decision_internal.h"

#include <string.h>

enum {
    DRAW_CHILDREN_ROOM = 256,
    DRAW_LINE_ROOM = 224
};

static uint32_t draw_text(panels_pen *pen, const char *part, core_str_t text, const char *variant) {
    panels_part(pen, part, "Text");
    panels_text(pen, "text", text);
    panels_prop(pen, "juiVerbatim", "true");
    if (variant[0] != '\0') panels_text(pen, "variant", core_str_from_cstr(variant));
    return 1;
}

static uint32_t draw_status(panels_pen *pen, const decision_facts *facts, core_buf_t *line) {
    core_str_t ending = panel_words_str(&facts->ending);
    core_buf_truncate(line, 0);
    decision_put(line, facts->kind == PANEL_ENTRY_READY ? "finished" : "failed");
    if (ending.len > 0) {
        decision_put(line, ": ");
        core_buf_put_str(line, ending);
    }
    return draw_text(pen, "status", core_buf_str(line), "");
}

static uint32_t draw_run_line(panels_pen *pen, const decision_facts *facts, core_buf_t *line) {
    core_buf_truncate(line, 0);
    decision_put(line, "run ");
    core_buf_put_u64(line, facts->run);
    decision_put(line, ", try ");
    core_buf_put_u64(line, facts->tries);
    return draw_text(pen, "run_line", core_buf_str(line), "caption");
}

static uint32_t draw_points(panels_pen *pen, const decision_facts *facts, core_buf_t *line) {
    core_buf_truncate(line, 0);
    if ((facts->has & PANEL_HAS_POINTS) == 0) {
        decision_put(line, "Points: not known");
    } else {
        core_buf_put_u64(line, facts->not_checked);
        decision_put(line, " not checked, ");
        core_buf_put_u64(line, facts->not_met);
        decision_put(line, " not met, ");
        core_buf_put_u64(line, facts->met);
        decision_put(line, " met");
    }
    return draw_text(pen, "points", core_buf_str(line), "");
}

static uint32_t draw_checks(panels_pen *pen, const decision_facts *facts, core_buf_t *line) {
    core_buf_truncate(line, 0);
    if ((facts->has & PANEL_HAS_CHECKS) == 0) {
        decision_put(line, "Checks: not known");
    } else {
        decision_put(line, "Checks: ");
        core_buf_put_u64(line, facts->failed);
        decision_put(line, " failed, ");
        core_buf_put_u64(line, facts->pending);
        decision_put(line, " pending, ");
        core_buf_put_u64(line, facts->passed);
        decision_put(line, " passed");
    }
    return draw_text(pen, "checks", core_buf_str(line), "");
}

static uint32_t draw_pull(panels_pen *pen, const decision_facts *facts, core_buf_t *line) {
    core_buf_truncate(line, 0);
    if ((facts->has & PANEL_HAS_PULL) == 0) {
        decision_put(line, "Pull request: not known");
    } else if (facts->pull == 0) {
        decision_put(line, "No pull request");
    } else {
        decision_put(line, "Pull request #");
        core_buf_put_u64(line, facts->pull);
    }
    return draw_text(pen, "pull", core_buf_str(line), "caption");
}

static uint32_t draw_change(panels_pen *pen, const decision_facts *facts, core_buf_t *line) {
    core_buf_truncate(line, 0);
    if ((facts->has & PANEL_HAS_CHANGE) == 0) {
        decision_put(line, "Change: not known");
    } else {
        core_buf_put_u64(line, facts->change.files);
        decision_put(line, facts->change.files == 1 ? " file, +" : " files, +");
        core_buf_put_u64(line, facts->change.added);
        decision_put(line, " -");
        core_buf_put_u64(line, facts->change.removed);
        decision_put(line, ", ");
        core_buf_put_u64(line, facts->change.opened);
        decision_put(line, " of ");
        core_buf_put_u64(line, facts->change.parts);
        decision_put(line, facts->change.parts == 1 ? " part opened" : " parts opened");
    }
    return draw_text(pen, "change", core_buf_str(line), "");
}

static uint32_t draw_marks(panels_pen *pen, const decision_facts *facts, core_buf_t *line) {
    core_buf_truncate(line, 0);
    if ((facts->has & PANEL_HAS_MARKS) == 0) {
        decision_put(line, "Nobody looked for keys yet");
    } else if (facts->change.marks == 0) {
        decision_put(line, "No line looks like a key or a path");
    } else {
        core_buf_put_u64(line, facts->change.marks);
        decision_put(line, facts->change.marks == 1 ? " line looks like a key or a path: nothing on this page is hidden"
                                                       : " lines look like a key or a path: nothing on this page is hidden");
    }
    return draw_text(pen, "marks", core_buf_str(line), "caption");
}

static bool draw_needs_open_first(const decision_facts *facts) {
    return (facts->can & PANEL_CAN_PUBLISH) != 0 && !decision_all_opened(facts);
}

enum { DRAW_NAME_ROOM = 16 };

static void draw_guarded_name(char room[DRAW_NAME_ROOM], uint32_t index) {
    core_buf_t name;
    if (!core_buf_init(&name, room, DRAW_NAME_ROOM)) return;
    decision_put(&name, "guarded_");
    core_buf_put_u64(&name, index);
}

static uint32_t draw_guarded_more(panels_pen *pen, uint32_t remaining, core_buf_t *line) {
    if (remaining == 0) return 0;
    core_buf_truncate(line, 0);
    core_buf_put_u64(line, remaining);
    decision_put(line, " more");
    return draw_text(pen, "guarded_more", core_buf_str(line), "caption");
}

static uint32_t draw_guarded(panels_pen *pen, const decision_facts *facts, core_buf_t *line) {
    char name[DRAW_NAME_ROOM];
    uint32_t parts;
    uint32_t shown = 0;
    core_buf_truncate(line, 0);
    decision_put_guarded_count(line, facts);
    parts = draw_text(pen, "guarded", core_buf_str(line), "");
    if ((facts->has & PANEL_HAS_GUARDED) == 0 || facts->guarded_total == 0) return parts;
    for (uint32_t index = 0; index < PANEL_GUARDED_MOST; index++) {
        if (facts->guarded[index].bytes == 0) continue;
        draw_guarded_name(name, index);
        parts += draw_text(pen, name, panel_words_str(&facts->guarded[index]), "caption");
        shown++;
    }
    return parts + draw_guarded_more(pen, facts->guarded_total - shown, line);
}

static void draw_children_guarded(core_buf_t *list, const decision_facts *facts) {
    char name[DRAW_NAME_ROOM];
    uint32_t shown = 0;
    decision_put(list, " guarded");
    if ((facts->has & PANEL_HAS_GUARDED) == 0 || facts->guarded_total == 0) return;
    for (uint32_t index = 0; index < PANEL_GUARDED_MOST; index++) {
        if (facts->guarded[index].bytes == 0) continue;
        draw_guarded_name(name, index);
        core_buf_put_char(list, ' ');
        decision_put(list, name);
        shown++;
    }
    if (facts->guarded_total > shown) decision_put(list, " guarded_more");
}

static void draw_children(core_buf_t *list, const decision_facts *facts) {
    core_buf_truncate(list, 0);
    decision_put(list, "head title status run_line points points_note checks pull change marks");
    if (draw_needs_open_first(facts)) decision_put(list, " open_first");
    draw_children_guarded(list, facts);
    if (facts->refused.bytes > 0) decision_put(list, " refused");
    if (facts->asks == PANEL_ASKS_PUBLISH || facts->asks == PANEL_ASKS_DISCARD) decision_put(list, " ask");
}

static uint32_t draw_body_top(panels_pen *pen, const decision_facts *facts, core_buf_t *line) {
    uint32_t parts = 0;
    parts += draw_text(pen, "title", panel_words_str(&facts->title), "");
    parts += draw_status(pen, facts, line);
    parts += draw_run_line(pen, facts, line);
    parts += draw_points(pen, facts, line);
    parts += draw_text(pen, "points_note", core_str_from_cstr("The agent says so itself."), "caption");
    parts += draw_checks(pen, facts, line);
    return parts + draw_pull(pen, facts, line);
}

static uint32_t draw_body_tail(panels_pen *pen, const decision_facts *facts, core_buf_t *line) {
    uint32_t parts = draw_change(pen, facts, line) + draw_marks(pen, facts, line);
    if (draw_needs_open_first(facts)) {
        parts += draw_text(pen, "open_first", core_str_from_cstr("Open every part of the change first"), "caption");
    }
    parts += draw_guarded(pen, facts, line);
    if (facts->refused.bytes > 0) parts += draw_text(pen, "refused", panel_words_str(&facts->refused), "");
    if (facts->asks == PANEL_ASKS_PUBLISH || facts->asks == PANEL_ASKS_DISCARD) parts += decision_draw_question(pen, facts, line);
    return parts;
}

static uint32_t draw_full(panels_pen *pen, const panel_row *row, const decision_facts *data) {
    char bytes[DRAW_CHILDREN_ROOM];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return 0;
    panels_part(pen, "", "Column");
    draw_children(&line, data);
    panels_children(pen, core_buf_cstr(&line));
    return 1 + parts_head(pen, row, &data->head) + draw_body_top(pen, data, &line) + draw_body_tail(pen, data, &line);
}

uint32_t decision_draw(panels_pen *pen, const void *facts) {
    const decision_facts *data = facts;
    const panel_row *row;
    if (pen == NULL || data == NULL || !panel_sound(&data->head)) return 0;
    if (data->change.opened > data->change.parts || decision_guarded_names(data) > data->guarded_total) return 0;
    row = panel_find(core_str_from_cstr("decision"));
    if (row == NULL) return 0;
    if (data->head.total == 0 && data->kind == PANEL_ENTRY_NOT_SAID) {
        panels_part(pen, "", "Column");
        panels_children(pen, "head");
        return 1 + parts_head(pen, row, &data->head);
    }
    return decision_sound(data) ? draw_full(pen, row, data) : 0;
}
