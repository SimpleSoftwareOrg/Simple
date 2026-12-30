#include <stdio.h>
#include <string.h>

#include "apps/factory/handback/handback.h"

enum { MAIN_SERVE_WORDS = 3, MAIN_CHECK_WORDS = 5, MAIN_LEAST_WORDS = 6, MAIN_LEAST_WORD = 5, MAIN_TEN = 10 };

static evhandback_report main_report;

static bool number_of(const char *word, uint64_t *out) {
    static const char digits[] = "0123456789";
    uint64_t value = 0;
    if (*word == '\0' || strlen(word) > MAIN_TEN) return false;
    for (; *word != '\0'; word++) {
        const char *found = strchr(digits, *word);
        if (found == NULL) return false;
        value = value * MAIN_TEN + (uint64_t)(found - digits);
    }
    *out = value;
    return true;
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
    if (count == MAIN_SERVE_WORDS && strcmp(words[1], "serve") == 0) return handback_serve(plan, words[2]);
    if (count != MAIN_CHECK_WORDS && count != MAIN_LEAST_WORDS) return usage();
    if (strcmp(words[1], "check") != 0) return usage();
    if (count == MAIN_LEAST_WORDS && !number_of(words[MAIN_LEAST_WORD], &paths.least_records)) return usage();
    paths.old_program = words[2];
    paths.source = words[3];
    paths.work = words[4];
    evhandback_verdict verdict = handback_check(plan, &paths, &main_report);
    (void)printf("old program: %s\n", paths.old_program);
    bool said = handback_say(stdout, plan, &main_report, handback_held_words());
    return said && verdict == EVHANDBACK_CAN_GO_BACK ? HANDBACK_CAN : HANDBACK_CANNOT;
}
