#include <signal.h>
#include <stdio.h>
#include <string.h>

#include "apps/factory/starter/starter.h"
#include "lib/base/core/parse.h"

enum {
    MOST_MS = 500,
    CODE_REFUSED = 1,
    CODE_WRONG = 2,
    READY_MS = 60000,
    TRIAL_MS = 600000,
    END_MS = 10000,
    PAUSE_MS = 1000,
    PAUSE_MOST_MS = 60000,
    TIME_MOST_MS = 86400000,
    ORDER_WORD = 2,
    FIRST_WORD = 3,
    OPTION_WORDS = 2
};

static const char usage[] =
    "usage: starter FOLDER run [--ready-ms N] [--trial-ms N] [--end-ms N] [--pause-ms N] [--pause-most-ms N]\n"
    "                          [--system NAME]... [-- WORD...]\n"
    "       starter FOLDER status | back | freeze | thaw | lift | take DIGEST\n";

extern void (*sigset(int32_t number, void (*handler)(int32_t)))(int32_t);

static volatile sig_atomic_t stop_asked;

static void on_signal(int32_t number) {
    (void)number;
    stop_asked = 1;
}

static void on_lost_output(int32_t number) {
    (void)number;
}

static bool take_signals(void) {
    if (sigset(SIGTERM, on_signal) == SIG_ERR || sigset(SIGINT, on_signal) == SIG_ERR) return false;
    return sigset(SIGPIPE, on_lost_output) != SIG_ERR;
}

static uint64_t *time_of(starter_times *times, const char *word) {
    if (strcmp(word, "--ready-ms") == 0) return &times->ready_ms;
    if (strcmp(word, "--trial-ms") == 0) return &times->trial_ms;
    if (strcmp(word, "--end-ms") == 0) return &times->end_ms;
    if (strcmp(word, "--pause-ms") == 0) return &times->pause_ms;
    return strcmp(word, "--pause-most-ms") == 0 ? &times->pause_most_ms : NULL;
}

static bool take_option(starter_setup *setup, const char *word, const char *value) {
    uint64_t *time = time_of(&setup->times, word);
    if (time != NULL) return core_parse_u64(core_str_from_cstr(value), time) && *time > 0 && *time <= TIME_MOST_MS;
    if (strcmp(word, "--system") != 0 || setup->system_count == STARTER_SYSTEMS) return false;
    if (!starter_name_fits(core_str_from_cstr(value))) return false;
    for (uint32_t index = 0; index < setup->system_count; index++) {
        if (strcmp(setup->systems[index], value) == 0) return false;
    }
    setup->systems[setup->system_count] = value;
    setup->system_count++;
    return true;
}

static bool read_setup(starter_setup *setup, char **word) {
    while (*word != NULL && strcmp(*word, "--") != 0) {
        if (word[1] == NULL || !take_option(setup, word[0], word[1])) return false;
        word += OPTION_WORDS;
    }
    setup->words = *word == NULL ? word : word + 1;
    return true;
}

static bool open_starter(starter *self, const starter_setup *setup) {
    if (!take_signals()) {
        (void)fputs("starter: the signals cannot be caught\n", stderr);
        return false;
    }
    if (starter_open(self, setup)) return true;
    (void)fprintf(stderr, "starter: cannot open %s: wrong folder, or another starter holds it\n", setup->folder);
    starter_close(self);
    return false;
}

static int32_t run(starter *self, const starter_setup *setup) {
    starter_state state = STARTER_WAITS;
    bool asked = false;
    if (!open_starter(self, setup)) return CODE_REFUSED;
    while (state != STARTER_DONE) {
        if (stop_asked != 0 && !asked) {
            asked = true;
            starter_end_program(self);
        }
        state = starter_turn(self, MOST_MS);
    }
    starter_close(self);
    return 0;
}

static int32_t order(starter *self, char **words) {
    char line[STARTER_ORDER_BYTES];
    core_buf_t into;
    core_buf_t answer;
    CORE_BUF_START(&into, line);
    core_buf_put_str(&into, core_str_from_cstr(words[ORDER_WORD]));
    if (words[FIRST_WORD] != NULL) {
        core_buf_put_char(&into, ' ');
        core_buf_put_str(&into, core_str_from_cstr(words[FIRST_WORD]));
    }
    if (core_buf_overflow(&into) || starter_order_read(core_buf_str(&into)).call == STARTER_NO_CALL) return CODE_WRONG;
    static char text[STARTER_ANSWER];
    CORE_BUF_START(&answer, text);
    if (!starter_ask(self, words[1], core_buf_str(&into), &answer)) {
        (void)fputs("starter: no answer: wrong folder, or a starter that begins or ends now\n", stderr);
        return CODE_REFUSED;
    }
    (void)fputs(text, stdout);
    return core_str_starts_with(core_buf_str(&answer), core_str_from_cstr("refused")) ? CODE_REFUSED : 0;
}

int32_t starter_main(starter *self, int32_t count, char **words, char **environment) {
    starter_setup setup = {.environment = environment, .times = {READY_MS, TRIAL_MS, END_MS, PAUSE_MS, PAUSE_MOST_MS}};
    int32_t code = CODE_WRONG;
    if (count > ORDER_WORD && strcmp(words[ORDER_WORD], "run") == 0) {
        setup.folder = words[1];
        if (read_setup(&setup, words + FIRST_WORD)) code = run(self, &setup);
    } else if (count > ORDER_WORD && count <= FIRST_WORD + 1) {
        code = order(self, words);
    }
    if (code == CODE_WRONG) (void)fputs(usage, stderr);
    return code;
}
