#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "apps/club/reads/club_reads.h"

enum { DIFF_PASSES = 0, DIFF_ASKS = 1, DIFF_ERROR = 2, DIFF_AFTER_ARG = 2, DIFF_REFUSED = 3, DIFF_ARGUMENTS = 3 };

static char before_bytes[CLUB_READS_BYTES];
static char after_bytes[CLUB_READS_BYTES];
static const char *const marks[] = {
    [CLUB_READS_SAME] = "", [CLUB_READS_SHOWN] = "shown", [CLUB_READS_ASK] = "needs a yes", [CLUB_READS_NEVER] = "refused",
    [CLUB_READS_BROKEN] = "broken"};

static bool read_answers(const char *path, char *into, core_str_t *answers) {
    FILE *file = fopen(path, "rb");
    size_t bytes;
    bool whole;
    if (file == NULL) return false;
    bytes = fread(into, 1, CLUB_READS_BYTES, file);
    whole = ferror(file) == 0 && bytes < CLUB_READS_BYTES;
    if (fclose(file) != 0) whole = false;
    *answers = (core_str_t){into, bytes};
    return whole;
}

static void print_part(const char *head, core_str_t text) {
    if (text.len == 0u) return;
    (void)fputs(head, stdout);
    (void)fwrite(text.ptr, 1, text.len, stdout);
}

static void print_finding(void *context, const club_reads_finding *finding) {
    (void)context;
    (void)printf("reads: %s", marks[finding->verdict]);
    print_part(": ", finding->person);
    print_part(", ", finding->call);
    (void)printf(": %s", club_reads_say(finding->change));
    print_part(": ", finding->row);
    (void)fputs("\n", stdout);
}

int main(int argc, char **argv) {
    static const int codes[] = {DIFF_PASSES, DIFF_PASSES, DIFF_ASKS, DIFF_REFUSED, DIFF_ERROR};
    club_reads_teller teller = {.tell = print_finding, .context = NULL};
    core_str_t before;
    core_str_t after;
    if (argc != DIFF_ARGUMENTS) return DIFF_ERROR;
    if (!read_answers(argv[1], before_bytes, &before) || !read_answers(argv[DIFF_AFTER_ARG], after_bytes, &after)) return DIFF_ERROR;
    return codes[club_reads_compare(before, after, &teller)];
}
