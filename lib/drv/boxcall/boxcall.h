#ifndef LIB_DRV_BOXCALL_BOXCALL_H
#define LIB_DRV_BOXCALL_BOXCALL_H

#include <stdbool.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/fmt/attemptfile/attemptfile.h"

typedef enum boxcall_answer {
    BOXCALL_UNKNOWN = 0,
    BOXCALL_MAY_START,
    BOXCALL_WAIT,
    BOXCALL_SETTLE,
    BOXCALL_ENDED,
    BOXCALL_NEVER
} boxcall_answer;

typedef enum boxcall_forgotten {
    BOXCALL_GONE = 0,
    BOXCALL_HELD,
    BOXCALL_NO_END,
    BOXCALL_OPEN,
    BOXCALL_FAILED
} boxcall_forgotten;

typedef enum boxcall_word { BOXCALL_WORD_START = 0, BOXCALL_WORD_SETTLE } boxcall_word;

typedef struct boxcall_runner {
    void (*run)(void *ctx, const char *word, const char *key);
    void *ctx;
} boxcall_runner;

typedef struct boxcall {
    ports_kfs_t files;
    ports_lock_t lock;
    boxcall_runner runner;
    core_str_t folder;
    attemptfile_closed closed;
    char scratch[ATTEMPTFILE_CLOSED_BYTES];
} boxcall;

__attribute__((warn_unused_result)) boxcall_answer boxcall_look(boxcall *call, const attemptfile_key *key, attemptfile_end *end);
__attribute__((warn_unused_result)) bool boxcall_order(const boxcall *call, const attemptfile_key *key, boxcall_word word);
__attribute__((warn_unused_result)) bool boxcall_stop(const boxcall *call, const attemptfile_key *key);
__attribute__((warn_unused_result)) boxcall_forgotten boxcall_forget(boxcall *call, const attemptfile_key *key);

#endif
