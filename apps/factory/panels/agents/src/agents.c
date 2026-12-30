#include "apps/factory/panels/agents/agents.h"

enum { AGENTS_SECOND_MOST = 255, AGENTS_TAIL_MOST = 96, AGENTS_STILL_MOST = 64 };

enum { AGENTS_COMMA_BYTES = sizeof ", " - 1 };

static void agents_put(core_buf_t *line, const char *words) {
    core_buf_put_str(line, core_str_from_cstr(words));
}

static core_str_t agents_project(const panel_project *project) {
    if (project->number == 0 || project->bytes == 0) return core_str_from_cstr("no project");
    return panel_project_str(project);
}

static void agents_tail(const panel_head *head, const panel_agent *agent, core_buf_t *tail) {
    if (agent->step > 0 && agent->steps > 0) {
        agents_put(tail, ", step ");
        core_buf_put_u64(tail, agent->step);
        agents_put(tail, " of ");
        core_buf_put_u64(tail, agent->steps);
    }
    if (agent->still_since_s != 0) {
        agents_put(tail, ", nothing moves for ");
        panel_put_age(tail, panel_age_s(head, agent->still_since_s));
    } else if (agent->since_s != 0) {
        agents_put(tail, ", for ");
        panel_put_age(tail, panel_age_s(head, agent->since_s));
    }
}

static void agents_fill(const void *facts, uint32_t index, parts_row *row, core_buf_t *note) {
    const agents_facts *data = facts;
    const panel_agent *agent = &data->rows[index];
    core_str_t doing = panel_words_str(&agent->doing);
    char bytes[AGENTS_TAIL_MOST];
    core_buf_t tail;
    row->key = agent->key;
    row->title = panel_words_str(&agent->title);
    row->state = agent->state;
    if (!core_buf_init(&tail, bytes, sizeof bytes)) return;
    agents_tail(&data->head, agent, &tail);
    core_buf_put_str(note, agents_project(&agent->project));
    if (doing.len > 0 && core_buf_len(note) + AGENTS_COMMA_BYTES + doing.len + core_buf_len(&tail) <= AGENTS_SECOND_MOST) {
        agents_put(note, ", ");
        core_buf_put_str(note, doing);
    }
    core_buf_put_str(note, core_buf_str(&tail));
}

static uint32_t agents_still_line(panels_pen *pen, uint32_t still) {
    char bytes[AGENTS_STILL_MOST];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return 0;
    core_buf_put_u64(&line, still);
    agents_put(&line, still == 1 ? " of them stands still" : " of them stand still");
    panels_part(pen, "still", "Text");
    panels_text(pen, "text", core_buf_str(&line));
    panels_prop(pen, "juiVerbatim", "true");
    panels_text(pen, "variant", core_str_from_cstr("caption"));
    return 1;
}

static const char *agents_children(uint32_t still, uint32_t count) {
    if (still > 0) return count > 0 ? "head still rows more" : "head still";
    return count > 0 ? "head rows more" : "head";
}

static uint32_t agents_draw_list(panels_pen *pen, const agents_facts *data) {
    const parts_rows list = {.facts = data, .fill = agents_fill, .open = "open", .count = data->count, .total = data->head.total,
                             .plain = data->head.plain};
    return parts_list(pen, &list);
}

uint32_t agents_draw(panels_pen *pen, const void *facts) {
    const agents_facts *data = facts;
    const panel_row *panel;
    uint32_t parts;
    if (data == NULL || !panel_sound(&data->head) || data->still > data->head.total) return 0;
    if (data->count > PANEL_LIST_MOST || data->count > data->head.total) return 0;
    panel = panel_find(core_str_from_cstr("agents"));
    if (panel == NULL) return 0;
    panels_part(pen, "", "Column");
    panels_children(pen, agents_children(data->still, data->count));
    parts = 1 + parts_head(pen, panel, &data->head);
    if (data->still > 0) parts += agents_still_line(pen, data->still);
    if (data->count > 0 || data->head.plain) parts += agents_draw_list(pen, data);
    return parts;
}
