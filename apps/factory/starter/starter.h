#ifndef APPS_FACTORY_STARTER_STARTER_H
#define APPS_FACTORY_STARTER_STARTER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/starter/src/starter_program.h"
#include "apps/factory/starter/src/starter_shelf.h"
#include "apps/factory/starter/starter_rules.h"
#include "lib/base/core/buf.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_flock/posix_flock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_unix/posix_unix.h"

enum {
    STARTER_FOLDER = 96,
    STARTER_PATH = 256,
    STARTER_WORDS = 64,
    STARTER_ENVIRONMENT = 512,
    STARTER_CALLERS = 4,
    STARTER_ORDER_BYTES = 80,
    STARTER_ANSWER = 2048
};

enum { STARTER_APP_FOLDER = 1, STARTER_SYSTEM_FOLDERS };

typedef struct starter_times {
    uint64_t ready_ms;
    uint64_t trial_ms;
    uint64_t end_ms;
    uint64_t pause_ms;
    uint64_t pause_most_ms;
} starter_times;

typedef struct starter_setup {
    const char *folder;
    char *const *words;
    char *const *environment;
    const char *systems[STARTER_SYSTEMS];
    uint32_t system_count;
    starter_times times;
} starter_setup;

typedef enum { STARTER_WAITS = 0, STARTER_LIVE, STARTER_ENDING, STARTER_STOPPED, STARTER_DONE } starter_state;

typedef struct starter_caller {
    uint64_t since_ms;
    uint32_t bytes;
    char order[STARTER_ORDER_BYTES];
} starter_caller;

typedef struct starter {
    starter_setup setup;
    char folder[STARTER_FOLDER];
    char pipe_path[STARTER_PATH];
    posix_clock_t clock;
    pflock lock;
    posix_fs_t folders[STARTER_SYSTEM_FOLDERS + STARTER_SYSTEMS];
    starter_shelf shelves[STARTER_SYSTEMS + 1];
    starter_program program;
    starter_note note;
    uint64_t key;
    starter_state state;
    bool note_whole;
    bool note_missing;
    bool known;
    bool settled;
    uint64_t next_ms;
    uint64_t pause_ms;
    punix_t listener;
    int32_t caller_fds[STARTER_CALLERS];
    int32_t wait_fds[STARTER_CALLERS + 1];
    starter_caller callers[STARTER_CALLERS];
    char *words[STARTER_WORDS];
    char *environment[STARTER_ENVIRONMENT];
    char program_path[STARTER_PATH];
    char pipe_word[STARTER_PATH];
    char run_word[STARTER_PATH];
    char system_words[STARTER_SYSTEMS][STARTER_PATH];
    char scratch[2 * STARTER_NOTE_BYTES];
    char answer[STARTER_ANSWER];
    char said[STARTER_PATH];
} starter;

__attribute__((warn_unused_result)) bool starter_open(starter *self, const starter_setup *setup);
__attribute__((warn_unused_result)) starter_state starter_turn(starter *self, uint32_t most_ms);
void starter_end_program(starter *self);
void starter_close(starter *self);

__attribute__((warn_unused_result)) bool starter_ask(starter *self, const char *folder, core_str_t order, core_buf_t *answer);

__attribute__((warn_unused_result)) int32_t starter_main(starter *self, int32_t count, char **words, char **environment);

#endif
