#ifndef APPS_FACTORY_STARTER_STARTER_RULES_H
#define APPS_FACTORY_STARTER_STARTER_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/verbook/verbook.h"

enum {
    STARTER_SYSTEMS = 4,
    STARTER_NAME = 24,
    STARTER_BOOT = 40,
    STARTER_HEX = 2 * VERBOOK_DIGEST,
    STARTER_BACKS_MOST = 3,
    STARTER_CUTS_MOST = 3,
    STARTER_LEAVES_MOST = 3,
    STARTER_NOTE_BYTES = 2048
};

typedef enum { STARTER_IDLE = 0, STARTER_BEGINS, STARTER_RUNS, STARTER_READY } starter_stage;

typedef enum { STARTER_WHY_NOT = 0, STARTER_WHY_OTHER, STARTER_WHY_LATE, STARTER_WHY_PERSON, STARTER_WHY_PROGRAM } starter_why;

typedef struct starter_part {
    char name[STARTER_NAME];
    verbook_digest digest;
} starter_part;

typedef struct starter_parts {
    starter_part rows[STARTER_SYSTEMS];
    uint32_t count;
} starter_parts;

typedef struct starter_note {
    uint64_t run;
    uint64_t process;
    uint64_t begun_ms;
    uint64_t key;
    uint64_t backs;
    uint64_t cuts;
    uint64_t leaves;
    uint64_t ends_ms;
    starter_stage stage;
    starter_why why;
    bool proven;
    char boot[STARTER_BOOT];
    verbook_digest digest;
    starter_parts attached;
    starter_parts left;
} starter_note;

typedef enum {
    STARTER_CLEAN = 0,
    STARTER_CRASH,
    STARTER_LATE,
    STARTER_UNSEEN,
    STARTER_NOT_BEGUN,
    STARTER_NOT_WHOLE
} starter_end;

typedef enum {
    STARTER_FINISH = 0,
    STARTER_AGAIN,
    STARTER_LEAVE_SYSTEMS,
    STARTER_GO_BACK,
    STARTER_STOP
} starter_next;

typedef enum { STARTER_NOTHING = 0, STARTER_SAYS_READY, STARTER_SAYS_ENDING, STARTER_SAYS_ATTACHED, STARTER_SAYS_DETACHED } starter_say;

typedef struct starter_word {
    starter_say say;
    starter_part part;
} starter_word;

typedef enum {
    STARTER_NO_CALL = 0,
    STARTER_STATUS,
    STARTER_BACK,
    STARTER_FREEZE,
    STARTER_THAW,
    STARTER_LIFT,
    STARTER_TAKE
} starter_call;

typedef struct starter_order {
    starter_call call;
    verbook_digest digest;
} starter_order;

void starter_rest(starter_note *note);
__attribute__((warn_unused_result)) starter_next starter_judge(starter_note *note, starter_end end);

__attribute__((warn_unused_result)) bool starter_name_fits(core_str_t name);
__attribute__((warn_unused_result)) bool starter_part_put(starter_parts *parts, core_str_t name, const verbook_digest *digest);
void starter_part_drop(starter_parts *parts, core_str_t name);
__attribute__((warn_unused_result)) const starter_part *starter_part_find(const starter_parts *parts, core_str_t name);

__attribute__((warn_unused_result)) bool starter_same(const verbook_digest *one, const verbook_digest *other);
void starter_hex_put(core_buf_t *into, const verbook_digest *digest);
__attribute__((warn_unused_result)) bool starter_hex_read(core_str_t text, verbook_digest *digest);

__attribute__((warn_unused_result)) bool starter_note_write(const starter_note *note, core_buf_t *into);
__attribute__((warn_unused_result)) bool starter_note_read(core_str_t text, starter_note *note, char again[STARTER_NOTE_BYTES]);
__attribute__((warn_unused_result)) starter_word starter_word_read(core_str_t line);
__attribute__((warn_unused_result)) starter_order starter_order_read(core_str_t line);

#endif
