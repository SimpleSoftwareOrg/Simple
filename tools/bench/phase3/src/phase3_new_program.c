#include <string.h>

#include "tools/bench/phase3/phase3_new.h"
#include "tools/bench/phase3/phase3_new_program.h"
#include "tools/bench/phase3/phase3_record.h"
#include "tools/bench/phase3/phase3_summary.h"
#include "tools/bench/phase3/src/phase3_files.h"

static phase3_plan_room plan_room;
static phase3_replay_room replay_room;
static char file_room[PHASE3_DATA_BYTES / 2u];

static const char usage_text[] =
    "usage: phase3_new plan\n"
    "       phase3_new replay <event file> verify|fold|refold <rounds>\n"
    "       phase3_new record <event file>\n"
    "       phase3_new summary <event file>\n"
    "       phase3_new state <event file>\n";

typedef struct command {
    const char *word;
    int count;
    phase3_new_exit (*run)(char **arguments, core_buf_t *out);
} command;

static phase3_new_exit say(core_buf_t *out, const char *lead, const char *detail, phase3_new_exit code) {
    core_buf_put_str(out, core_str_from_cstr(lead));
    core_buf_put_str(out, core_str_from_cstr(detail));
    core_buf_put_char(out, '\n');
    return code;
}

static bool pass_of(const char *word, phase3_pass *pass) {
    static const char *const words[] = {"verify", "fold", "refold"};
    for (uint32_t index = 0; index < 3u; index++) {
        if (strcmp(word, words[index]) == 0) {
            *pass = (phase3_pass)index;
            return true;
        }
    }
    return false;
}

static phase3_new_exit print_plan(char **arguments, core_buf_t *out) {
    (void)arguments;
    if (!phase3_plan_print(&plan_room, out)) {
        return say(out, "the plan did not build or print", "", PHASE3_NEW_EXIT_FAIL);
    }
    return PHASE3_NEW_EXIT_OK;
}

static phase3_new_exit replay(char **arguments, core_buf_t *out) {
    phase3_pass pass = PHASE3_VERIFY;
    uint32_t rounds = 0;
    size_t length = 0;
    bool fine;
    if (!pass_of(arguments[3], &pass) || !phase3_rounds_read(arguments[4], PHASE3_ROUNDS_MAX, &rounds)) {
        return say(out, usage_text, "", PHASE3_NEW_EXIT_USAGE);
    }
    if (!phase3_file_read(arguments[2], file_room, sizeof file_room, &length)) {
        return say(out, "cannot read ", arguments[2], PHASE3_NEW_EXIT_USAGE);
    }
    fine = phase3_replay_run(&replay_room, (core_str_t){file_room, length}, pass, rounds);
    phase3_replay_print(&replay_room, out);
    return fine ? PHASE3_NEW_EXIT_OK : PHASE3_NEW_EXIT_FAIL;
}

static phase3_new_exit record(char **arguments, core_buf_t *out) {
    const char *path = arguments[2];
    core_str_t made = phase3_record();
    if (made.len == 0) return say(out, "the case did not record", "", PHASE3_NEW_EXIT_FAIL);
    if (!phase3_file_write(path, made.ptr, made.len)) return say(out, "cannot write ", path, PHASE3_NEW_EXIT_USAGE);
    return PHASE3_NEW_EXIT_OK;
}

static phase3_new_exit summary(char **arguments, core_buf_t *out) {
    const char *path = arguments[2];
    size_t length = 0;
    if (!phase3_file_read(path, file_room, sizeof file_room, &length)) return say(out, "cannot read ", path, PHASE3_NEW_EXIT_USAGE);
    if (!phase3_summary((core_str_t){file_room, length}, out)) return say(out, "cannot sum up ", path, PHASE3_NEW_EXIT_FAIL);
    return PHASE3_NEW_EXIT_OK;
}

static phase3_new_exit state(char **arguments, core_buf_t *out) {
    const char *path = arguments[2];
    size_t length = 0;
    if (!phase3_file_read(path, file_room, sizeof file_room, &length)) return say(out, "cannot read ", path, PHASE3_NEW_EXIT_USAGE);
    if (!phase3_replay_run(&replay_room, (core_str_t){file_room, length}, PHASE3_FOLD_ONLY, 1) ||
        !phase3_state_print(&replay_room, out)) {
        return say(out, "cannot sum up the state of ", path, PHASE3_NEW_EXIT_FAIL);
    }
    return PHASE3_NEW_EXIT_OK;
}

static const command commands[] = {
    {"plan", 2, print_plan}, {"record", 3, record}, {"summary", 3, summary}, {"state", 3, state}, {"replay", 5, replay},
};

phase3_new_exit phase3_new_program(int count, char **arguments, core_buf_t *out) {
    if (arguments != NULL && count >= 2) {
        for (size_t index = 0; index < sizeof commands / sizeof commands[0]; index++) {
            if (count != commands[index].count || strcmp(arguments[1], commands[index].word) != 0) continue;
            return commands[index].run(arguments, out);
        }
    }
    return say(out, usage_text, "", PHASE3_NEW_EXIT_USAGE);
}
