#include "lib/fmt/briefform/src/briefform_internal.h"

static void put_job(core_buf_t *into, const briefform_parts *parts) {
    const briefform_job *job = briefform_job_at(parts->job);
    briefform_put_word(into, "# Your job: ");
    briefform_put_word(into, job->name);
    core_buf_put_char(into, '\n');
    briefform_put_word(into, job->does);
    core_buf_put_char(into, '\n');
    briefform_put_word(into, briefform_fixed.common);
    briefform_put_own(into, parts->house);
}

static void put_goals(core_buf_t *into, const briefform_parts *parts) {
    briefform_put_heading(into, "Goal");
    briefform_put_word(into, briefform_fixed.goals);
    for (uint32_t place = 0; place < parts->goal_count; place++) {
        if (!parts->goals[place].outside) briefform_put_word(into, "- ");
        briefform_put_text(into, &parts->goals[place]);
    }
}

static void put_wanted(core_buf_t *into, const char *title, const briefform_text *text) {
    briefform_put_heading(into, title);
    if (text->outside) briefform_put_word(into, briefform_fixed.wanted);
    briefform_put_text(into, text);
}

static void put_folders(core_buf_t *into, const briefform_parts *parts) {
    briefform_put_heading(into, "Folders you may change");
    if (parts->folder_count == 0) briefform_put_word(into, "None.\n");
    for (uint32_t place = 0; place < parts->folder_count; place++) {
        briefform_put_word(into, "- ");
        briefform_put_own(into, parts->folders[place]);
    }
}

static void put_section(core_buf_t *into, const char *title, const briefform_text *text, bool left_out) {
    if (text->words.len == 0) return;
    briefform_put_heading(into, title);
    if (left_out) briefform_put_word(into, briefform_fixed.left_out);
    else briefform_put_text(into, text);
}

static void put_known(core_buf_t *into, const briefform_parts *parts, uint32_t left_out) {
    put_section(into, "Map of the repository", &parts->map, (left_out & BRIEFFORM_MAP) != 0);
    put_section(into, "Decisions of people", &parts->decisions, (left_out & BRIEFFORM_DECISIONS) != 0);
    put_section(into, "The run before", &parts->before, false);
    put_section(into, "Its patch", &parts->patch, (left_out & BRIEFFORM_PATCH) != 0);
    put_section(into, "What failed", &parts->failed, false);
}

size_t briefform_render(core_buf_t *into, const briefform_parts *parts, const briefform_brief *shape) {
    put_job(into, parts);
    size_t same_bytes = core_buf_len(into);
    put_goals(into, parts);
    put_wanted(into, "Task", &parts->task);
    put_wanted(into, "Done when", &parts->done_when);
    put_folders(into, parts);
    put_known(into, parts, shape->left_out);
    briefform_put_remarks(into, parts, shape->remarks_given);
    briefform_put_rules(into, &parts->design);
    briefform_put_form(into, parts);
    return same_bytes;
}
