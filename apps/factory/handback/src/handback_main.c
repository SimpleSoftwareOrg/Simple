#include <stdio.h>
#include <string.h>

#include "apps/factory/handback/handback.h"
#include "lib/base/core/parse.h"

enum { MAIN_SERVE_WORDS = 3, MAIN_CHECK_WORDS = 5, MAIN_LEAST_WORDS = 6, MAIN_LEAST_WORD = 5, MAIN_MOST_DIGITS = 10 };

enum { MAIN_SERVED_WORD = 2 };

enum { MAIN_PROGRAM_WORD = 2, MAIN_SOURCE_WORD, MAIN_WORK_WORD };

static evhandback_report main_report;

static bool number_of(const char *word, uint64_t *out) {
    const core_str_t text = core_str_from_cstr(word);
    return text.len <= MAIN_MOST_DIGITS && core_parse_u64(text, out);
}

static int32_t usage(void) {
    (void)fputs("usage: factory-handback check OLD-PROGRAM RECORDED-DIR WORK-DIR [LEAST-RECORDS]\n"
                "       factory-handback serve WORK-DIR\n"
                "0: the old program can go on with what this one writes, 1: it cannot, 2: usage\n",
                stderr);
    return HANDBACK_USAGE;
}

int32_t handback_main(const handback_plan *plan, int32_t count, char *const *words) {
    handback_paths paths = {.least_records = HANDBACK_LEAST_RECORDS};
    if (count == MAIN_SERVE_WORDS && strcmp(words[1], "serve") == 0) return handback_serve(plan, words[MAIN_SERVED_WORD]);
    if (count != MAIN_CHECK_WORDS && count != MAIN_LEAST_WORDS) return usage();
    if (strcmp(words[1], "check") != 0) return usage();
    if (count == MAIN_LEAST_WORDS && !number_of(words[MAIN_LEAST_WORD], &paths.least_records)) return usage();
    paths.old_program = words[MAIN_PROGRAM_WORD];
    paths.source = words[MAIN_SOURCE_WORD];
    paths.work = words[MAIN_WORK_WORD];
    evhandback_verdict verdict = handback_check(plan, &paths, &main_report);
    (void)printf("old program: %s\n", paths.old_program);
    bool said = handback_say(stdout, plan, &main_report, handback_held_words());
    return said && verdict == EVHANDBACK_CAN_GO_BACK ? HANDBACK_CAN : HANDBACK_CANNOT;
}
