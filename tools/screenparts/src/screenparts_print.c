#include "tools/screenparts/src/screenparts_internal.h"

static const char *const print_kinds[] = {
    "", "SCREENDOC_WORDS", "SCREENDOC_PICTURE", "SCREENDOC_ICON", "SCREENDOC_CHOICE", "SCREENDOC_CHILD", "SCREENDOC_CHILDREN", "SCREENDOC_PRESS",
    "SCREENDOC_NUMBER", "SCREENDOC_FLAG",    "SCREENDOC_DAY",  "SCREENDOC_SHOWN", "SCREENDOC_FIELD", "SCREENDOC_FAULT", "SCREENDOC_WRITTEN",
    "SCREENDOC_ROWS",   "SCREENDOC_POINT",   "SCREENDOC_AMOUNT", "SCREENDOC_STATE",
};

static void print_text(core_buf_t *source, const char *text) {
    core_buf_put_str(source, core_str_from_cstr(text));
}

static void print_quoted(core_buf_t *source, core_str_t text) {
    core_buf_put_char(source, '"');
    core_buf_put_str(source, text);
    core_buf_put_char(source, '"');
}

static void print_small(core_buf_t *source, core_str_t name) {
    for (size_t index = 0; index < name.len; index++) {
        char letter = name.ptr[index];
        bool large = letter >= 'A' && letter <= 'Z';
        if (large && index > 0) core_buf_put_char(source, '_');
        core_buf_put_char(source, large ? (char)(letter - 'A' + 'a') : letter);
    }
}

static void print_field(core_buf_t *source, const char *name, uint64_t number) {
    print_text(source, ", .");
    print_text(source, name);
    print_text(source, " = ");
    core_buf_put_u64(source, number);
}

static void print_choices(const screenparts_job *job, const screenparts_part *part, const screenparts_setting *setting) {
    core_buf_t *source = job->source;
    if (setting->kind != SCREENPARTS_CHOICE) return;
    print_text(source, "static const char *const ");
    print_small(source, part->name);
    core_buf_put_char(source, '_');
    print_small(source, setting->name);
    print_text(source, "[] = {");
    for (size_t index = 0; index < json_len(setting->chosen); index++) {
        print_text(source, index == 0 ? "" : ", ");
        print_quoted(source, screenparts_text(json_at(setting->chosen, index)));
    }
    print_text(source, "};\n");
}

static void print_choice_field(core_buf_t *source, const screenparts_part *part, const screenparts_setting *setting) {
    print_text(source, ", .choices = ");
    print_small(source, part->name);
    core_buf_put_char(source, '_');
    print_small(source, setting->name);
    print_field(source, "choice_count", json_len(setting->chosen));
    if (screenparts_takes(setting->schema, "FunctionCall")) print_text(source, ", .computed = true");
    if (screenparts_takes(setting->schema, "DataBinding")) print_text(source, ", .bound = true");
}

static void print_setting(const screenparts_job *job, const screenparts_part *part, const screenparts_setting *setting) {
    core_buf_t *source = job->source;
    int64_t most = 0;
    print_text(source, "    {.name = ");
    print_quoted(source, setting->name);
    print_text(source, ", .kind = ");
    print_text(source, print_kinds[setting->kind]);
    if (setting->kind == SCREENPARTS_CHOICE) print_choice_field(source, part, setting);
    if (setting->kind == SCREENPARTS_NUMBER && json_get_i64(setting->chosen, &most)) {
        print_field(source, "least", screenparts_least(part, setting));
        print_field(source, "most", (uint64_t)most);
    }
    if (screenparts_needed(job, part, setting->name)) print_text(source, ", .needed = true");
    print_text(source, "},\n");
}

static bool print_settings(const screenparts_job *job, const screenparts_part *part) {
    screenparts_setting setting;
    for (size_t index = 0; index < json_len(part->chosen); index++) {
        if (!screenparts_setting_at(job, part, index, &setting)) return false;
        print_choices(job, part, &setting);
    }
    print_text(job->source, "static const screendoc_setting ");
    print_small(job->source, part->name);
    print_text(job->source, "_settings[] = {\n");
    for (size_t index = 0; index < json_len(part->chosen); index++) {
        if (!screenparts_setting_at(job, part, index, &setting)) return false;
        print_setting(job, part, &setting);
    }
    print_text(job->source, "};\n\n");
    return screenparts_complete(job, part);
}

static void print_part(const screenparts_job *job, const screenparts_part *part) {
    print_text(job->source, "    {.name = ");
    print_quoted(job->source, part->name);
    if (part->catalog != NULL) {
        print_text(job->source, ", .catalog = ");
        print_quoted(job->source, screenparts_text(part->catalog));
    }
    print_text(job->source, ", .settings = ");
    print_small(job->source, part->name);
    print_text(job->source, "_settings");
    print_field(job->source, "setting_count", json_len(part->chosen));
    print_text(job->source, "},\n");
}

static void print_icons(const screenparts_job *job) {
    const json_value_t *icons = screenparts_get(job->selection, "icons");
    print_text(job->source, "const char *const screendoc_icons[] = {\n");
    for (size_t index = 0; index < json_len(icons); index++) {
        print_text(job->source, "    ");
        print_quoted(job->source, screenparts_text(json_at(icons, index)));
        print_text(job->source, ",\n");
    }
    print_text(job->source, "};\nconst uint32_t screendoc_icon_count = ");
    core_buf_put_u64(job->source, json_len(icons));
    print_text(job->source, ";\n\n");
}

bool screenparts_print(const screenparts_job *job) {
    const json_value_t *chosen = screenparts_get(job->selection, "parts");
    screenparts_part part;
    print_text(job->source, "#include \"lib/view/screendoc/kinds/screendoc_kinds.h\"\n\nconst char screendoc_catalog[] = ");
    print_quoted(job->source, screenparts_text(screenparts_get(job->basic, "catalogId")));
    print_text(job->source, ";\n\n");
    print_icons(job);
    for (size_t index = 0; index < json_len(chosen); index++) {
        if (!screenparts_part_at(job, index, &part) || !print_settings(job, &part)) return false;
    }
    print_text(job->source, "const screendoc_kind screendoc_kinds[] = {\n");
    for (size_t index = 0; index < json_len(chosen); index++) {
        if (!screenparts_part_at(job, index, &part)) return false;
        print_part(job, &part);
    }
    print_text(job->source, "};\nconst uint32_t screendoc_kind_count = ");
    core_buf_put_u64(job->source, json_len(chosen));
    print_text(job->source, ";\n");
    return !core_buf_overflow(job->source);
}
