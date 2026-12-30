#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "apps/club/app/club_shape.h"
#include "lib/base/core/str.h"

enum { DIFF_SAFE = 0, DIFF_REFUSED = 1, DIFF_ERROR = 2, DIFF_AFTER_ARG = 2, DIFF_ARGUMENTS = 3, DIFF_USED_UP = 4, DIFF_SAY_BYTES = 4096 };

static char g_before[CLUB_SHAPE_BYTES];
static char g_after[CLUB_SHAPE_BYTES];
static char g_said[DIFF_SAY_BYTES];

static bool read_shape(const char *path, char *into, core_str_t *shape) {
    FILE *file = fopen(path, "rb");
    size_t bytes;
    bool whole;
    if (file == NULL) return false;
    bytes = fread(into, 1, CLUB_SHAPE_BYTES, file);
    whole = ferror(file) == 0 && bytes < CLUB_SHAPE_BYTES;
    if (fclose(file) != 0) whole = false;
    *shape = (core_str_t){into, bytes};
    return whole;
}

static void print_line(const char *head, const char *text, size_t bytes) {
    (void)fputs(head, stdout);
    (void)fwrite(text, 1, bytes, stdout);
    (void)fputs("\n", stdout);
}

static int refuse(const club_shape_report *report) {
    const char *step = club_shape_step(report);
    size_t bytes = club_shape_say(report, g_said, sizeof g_said);
    print_line("shape: offending row: ", report->row, report->row_bytes);
    print_line("shape: ", g_said, bytes);
    (void)printf("shape: docs/architecture.md 6.4: %s\n", step == NULL ? "see the table" : step);
    return report->finding == CLUB_SHAPE_USED_UP ? DIFF_USED_UP : DIFF_REFUSED;
}

int main(int argc, char **argv) {
    core_str_t before;
    core_str_t after;
    club_shape_report report;
    club_shape_finding finding;
    if (argc != DIFF_ARGUMENTS) return DIFF_ERROR;
    if (!read_shape(argv[1], g_before, &before) || !read_shape(argv[DIFF_AFTER_ARG], g_after, &after)) return DIFF_ERROR;
    finding = club_shape_compare(before, after, &report);
    if (finding != CLUB_SHAPE_SAME && finding != CLUB_SHAPE_STALE) return refuse(&report);
    return puts(finding == CLUB_SHAPE_SAME ? "shape: unchanged" : "shape: additions only") < 0 ? DIFF_ERROR : DIFF_SAFE;
}
