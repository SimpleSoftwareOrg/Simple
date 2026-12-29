#ifndef LIB_FMT_LANDORDER_LANDORDER_H
#define LIB_FMT_LANDORDER_LANDORDER_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { LANDORDER_BYTES = 262144, LANDORDER_STORE_BYTES = 262145 };

enum {
    LANDORDER_CHANGES = 16,
    LANDORDER_REDS = 16,
    LANDORDER_AGREEMENTS = 64,
    LANDORDER_FOLDERS = 32,
    LANDORDER_PATHS = 512,
    LANDORDER_TARGETS = 256
};

enum {
    LANDORDER_ID_BYTES = 40,
    LANDORDER_DIGEST_BYTES = 64,
    LANDORDER_PLACE_BYTES = 1024,
    LANDORDER_NAME_BYTES = 255,
    LANDORDER_RED_BYTES = 512,
    LANDORDER_WHY_BYTES = 400,
    LANDORDER_PATH_BYTES = 4096,
    LANDORDER_MESSAGE_BYTES = 65536,
    LANDORDER_QUESTION_BYTES = 1024
};

typedef enum {
    LANDORDER_FORM_FIT = 1,
    LANDORDER_FORM_MOVE,
    LANDORDER_FORM_AGREEMENT,
    LANDORDER_FORM_COPY,
    LANDORDER_FORM_FITTED,
    LANDORDER_FORM_MOVED,
    LANDORDER_FORM_COPIED,
    LANDORDER_FORM_NOT_AGREED
} landorder_form;

typedef enum {
    LANDORDER_FINE = 0,
    LANDORDER_UNKNOWN_FORM,
    LANDORDER_CUT_OFF,
    LANDORDER_LINE_UNKNOWN,
    LANDORDER_LINE_MISSING,
    LANDORDER_LINE_TWICE,
    LANDORDER_BAD_VALUE,
    LANDORDER_TOO_LONG,
    LANDORDER_TOO_MANY,
    LANDORDER_TEXT_AFTER_END
} landorder_fault;

typedef enum {
    LANDORDER_MAKE_TREES = 1,
    LANDORDER_MAKE_COMMITS,
    LANDORDER_MAKE_TAKING_BACK
} landorder_make_word;

typedef enum {
    LANDORDER_MOVES_LATEST = 1,
    LANDORDER_MOVES_GOOD
} landorder_moves_word;

typedef enum {
    LANDORDER_BECAUSE_UNSTEADY = 1,
    LANDORDER_BECAUSE_OWED_BY_LANDING,
    LANDORDER_BECAUSE_OWED_BY_CHANGE
} landorder_because_word;

typedef enum {
    LANDORDER_KIND_READER = 1,
    LANDORDER_KIND_BREAK,
    LANDORDER_KIND_PROTECTED_FILE,
    LANDORDER_KIND_TAKEN_BACK_BY_RULE,
    LANDORDER_KIND_READ_AFTER
} landorder_kind_word;

typedef enum {
    LANDORDER_CLASS_NONE = 1,
    LANDORDER_CLASS_REPAIR_LATEST,
    LANDORDER_CLASS_REPAIR_PRODUCTION
} landorder_class_word;

typedef enum {
    LANDORDER_BUILT_ON_NOT_KNOWN = 1,
    LANDORDER_BUILT_ON_NOTHING,
    LANDORDER_BUILT_ON_SAME_FOLDERS,
    LANDORDER_BUILT_ON_FOLDERS_THAT_USE_THEM
} landorder_built_on_word;

typedef enum {
    LANDORDER_LAYOUT_NOT_KNOWN = 1,
    LANDORDER_LAYOUT_NO,
    LANDORDER_LAYOUT_YES
} landorder_layout_word;

typedef enum {
    LANDORDER_PROTECTED_NOT_KNOWN = 1,
    LANDORDER_PROTECTED_NOBODY,
    LANDORDER_PROTECTED_TWO_READERS,
    LANDORDER_PROTECTED_OWNER,
    LANDORDER_PROTECTED_JUDGE_ALONE
} landorder_protected_word;

typedef enum {
    LANDORDER_FITTED_FITS = 1,
    LANDORDER_FITTED_CONFLICT_WITH_LATEST,
    LANDORDER_FITTED_CONFLICT_WITH_CHANGE,
    LANDORDER_FITTED_MAKE_AGAIN,
    LANDORDER_FITTED_REFUSED,
    LANDORDER_FITTED_NOT_HERE
} landorder_fitted_word;

typedef enum {
    LANDORDER_MOVED_MOVED = 1,
    LANDORDER_MOVED_WAS_DONE,
    LANDORDER_MOVED_NOT_DONE,
    LANDORDER_MOVED_MOVED_BY_OTHER,
    LANDORDER_MOVED_REFUSED,
    LANDORDER_MOVED_STOP_THE_LINE,
    LANDORDER_MOVED_NOT_HERE
} landorder_moved_word;

typedef enum {
    LANDORDER_COPIED_DONE = 1,
    LANDORDER_COPIED_WAS_DONE,
    LANDORDER_COPIED_MOVED_THERE,
    LANDORDER_COPIED_REFUSED_THERE,
    LANDORDER_COPIED_NOT_REACHED,
    LANDORDER_COPIED_REFUSED
} landorder_copied_word;

typedef enum {
    LANDORDER_NOT_AGREED_READER = 1,
    LANDORDER_NOT_AGREED_OWNER,
    LANDORDER_NOT_AGREED_STOPPED
} landorder_not_agreed_word;

typedef struct landorder_refusal {
    landorder_fault fault;
    uint32_t line;
} landorder_refusal;

typedef struct landorder_number {
    uint32_t change;
    uint32_t version;
} landorder_number;

typedef struct landorder_change {
    landorder_number change;
    core_str_t commit;
    core_str_t author;
    core_str_t message;
} landorder_change;

typedef struct landorder_fit {
    core_str_t repository;
    core_str_t latest;
    uint32_t make;
    uint32_t landing;
    uint64_t time;
    core_str_t question;
    uint32_t undoes;
    uint32_t changes;
    landorder_change change[LANDORDER_CHANGES];
} landorder_fit;

typedef struct landorder_folder {
    core_str_t folder;
} landorder_folder;

typedef struct landorder_agreement {
    landorder_number agreement;
    core_str_t commit;
    uint32_t who;
    uint32_t kind;
    uint32_t class;
    uint64_t settled;
    uint32_t cluster;
    uint32_t epoch;
    uint64_t run;
    uint32_t run_cluster;
    uint32_t run_epoch;
    uint32_t undoes;
    uint32_t folders;
    landorder_folder folder[LANDORDER_FOLDERS];
} landorder_agreement;

typedef struct landorder_red {
    core_str_t red;
    uint32_t because;
    uint32_t proof;
} landorder_red;

typedef struct landorder_move {
    core_str_t repository;
    uint32_t moves;
    core_str_t old;
    core_str_t new;
    uint64_t writer;
    core_str_t question;
    core_str_t order;
    core_str_t answer;
    uint32_t reds;
    uint32_t agreements;
    landorder_red red[LANDORDER_REDS];
    landorder_agreement agreement[LANDORDER_AGREEMENTS];
} landorder_move;

typedef struct landorder_copy {
    core_str_t repository;
    core_str_t place;
    core_str_t name;
    core_str_t old;
    core_str_t new;
    core_str_t key;
} landorder_copy;

typedef struct landorder_target {
    core_str_t target;
} landorder_target;

typedef struct landorder_path {
    core_str_t path;
} landorder_path;

typedef struct landorder_step {
    core_str_t tree;
    core_str_t made;
    uint32_t built_on;
    uint32_t built_on_landing;
    uint32_t layout;
    uint32_t protected;
    uint32_t folders;
    landorder_folder folder[LANDORDER_FOLDERS];
} landorder_step;

typedef struct landorder_fitted {
    core_str_t order;
    uint32_t result;
    landorder_number with;
    core_str_t why;
    uint32_t steps;
    uint32_t found;
    uint32_t paths;
    uint32_t targets;
    landorder_step step[LANDORDER_CHANGES];
    landorder_path path[LANDORDER_PATHS];
    landorder_target target[LANDORDER_TARGETS];
} landorder_fitted;

typedef struct landorder_moved {
    core_str_t order;
    uint32_t result;
    core_str_t commit;
    uint32_t landing;
    core_str_t why;
} landorder_moved;

typedef struct landorder_copied {
    core_str_t order;
    uint32_t result;
    core_str_t commit;
    core_str_t why;
} landorder_copied;

typedef struct landorder_not_agreed {
    landorder_number change;
    core_str_t commit;
    uint32_t who;
    uint32_t why;
    uint64_t settled;
    uint32_t cluster;
    uint32_t epoch;
    uint64_t run;
    uint32_t run_cluster;
    uint32_t run_epoch;
} landorder_not_agreed;

typedef struct landorder {
    landorder_form form;
    struct {
        landorder_fit fit;
        landorder_move move;
        landorder_agreement agreement;
        landorder_copy copy;
        landorder_fitted fitted;
        landorder_moved moved;
        landorder_copied copied;
        landorder_not_agreed not_agreed;
    } content;
} landorder;

__attribute__((warn_unused_result)) landorder_refusal landorder_read(landorder *order, landorder_form form, core_str_t text);
__attribute__((warn_unused_result)) landorder_fault landorder_write(core_buf_t *into, const landorder *order);
__attribute__((warn_unused_result)) const char *landorder_fault_text(landorder_fault fault);

#endif
