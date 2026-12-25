#include "tools/mockupplaces/src/mockupplaces_internal.h"

enum { PRINT_LINE = 150, PRINT_ENTRY = 160, PRINT_INDENT = 4 };

static const char *const print_kinds[] = {"", "MOCKUP_PART", "MOCKUP_PARTS", "MOCKUP_ACTION", "MOCKUP_BOUND", "MOCKUP_PLAIN"};

static void print_text(core_buf_t *source, const char *text) {
    core_buf_put_str(source, core_str_from_cstr(text));
}

static void print_field(core_buf_t *source, const char *name, uint32_t number) {
    print_text(source, name);
    core_buf_put_u64(source, number);
}

static void print_name(core_buf_t *source, core_str_t name) {
    print_text(source, "{.name = \"");
    core_buf_put_str(source, name);
    core_buf_put_char(source, '"');
}

void mockupplaces_print_head(const mockupplaces_job *job) {
    print_text(job->source, "#include \"lib/view/mockup/mockup_places.h\"\n\nconst char *const mockup_catalogs[] = {\n");
    for (uint32_t index = 0; index < job->catalog_count; index++) {
        print_text(job->source, "    \"");
        core_buf_put_str(job->source, mockupplaces_text(mockupplaces_get(job->catalogs[index], "catalogId")));
        print_text(job->source, "\",\n");
    }
    mockupplaces_print_close(job, "catalog", job->catalog_count);
}

void mockupplaces_print_open(const mockupplaces_job *job, const char *what) {
    print_text(job->source, "\nconst mockup_");
    print_text(job->source, what);
    print_text(job->source, " mockup_");
    print_text(job->source, what);
    print_text(job->source, "s[] = {\n");
}

void mockupplaces_print_close(const mockupplaces_job *job, const char *what, uint32_t count) {
    print_text(job->source, "};\nconst uint32_t mockup_");
    print_text(job->source, what);
    print_field(job->source, "_count = ", count);
    print_text(job->source, ";\n");
}

void mockupplaces_print_places(const mockupplaces_job *job) {
    char bytes[PRINT_ENTRY];
    core_buf_t entry;
    size_t column = 0;
    for (uint32_t index = 0; index < job->row_count && core_buf_init(&entry, bytes, sizeof bytes); index++) {
        print_name(&entry, core_str_from_cstr(job->rows[index].place));
        print_text(&entry, ", .kind = ");
        print_text(&entry, print_kinds[job->rows[index].kind]);
        print_text(&entry, "},");
        if (column > 0 && column + core_buf_len(&entry) + 1 > PRINT_LINE) {
            core_buf_put_char(job->source, '\n');
            column = 0;
        }
        print_text(job->source, column == 0 ? "    " : " ");
        core_buf_put_str(job->source, core_buf_str(&entry));
        column += core_buf_len(&entry) + (column == 0 ? PRINT_INDENT : 1);
    }
    core_buf_put_char(job->source, '\n');
}

void mockupplaces_print_component(const mockupplaces_job *job, core_str_t name, uint32_t catalog) {
    print_text(job->source, "    ");
    print_name(job->source, name);
    print_field(job->source, ", .catalog = ", catalog);
    print_field(job->source, ", .first = ", job->first);
    print_field(job->source, ", .count = ", job->row_count);
    print_text(job->source, "},\n");
}

void mockupplaces_print_function(const mockupplaces_job *job, core_str_t name, uint32_t catalog, const char *effect) {
    print_text(job->source, "    ");
    print_name(job->source, name);
    print_field(job->source, ", .catalog = ", catalog);
    print_text(job->source, ", .effect = ");
    print_text(job->source, effect);
    print_text(job->source, "},\n");
}
