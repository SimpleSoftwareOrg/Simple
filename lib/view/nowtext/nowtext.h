#ifndef LIB_VIEW_NOWTEXT_NOWTEXT_H
#define LIB_VIEW_NOWTEXT_NOWTEXT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    NOWTEXT_MOST = 4000,
    NOWTEXT_TITLE_SIGNS = 80,
    NOWTEXT_PROJECT_SIGNS = 24,
    NOWTEXT_KIND_SIGNS = 16,
    NOWTEXT_FOLDER_SIGNS = 48,
    NOWTEXT_FOLDERS_SHOWN = 2,
    NOWTEXT_SILENT_MS = 600000
};

typedef enum nowtext_wait {
    NOWTEXT_NOT_SAID = 0,
    NOWTEXT_PERSON,
    NOWTEXT_ITEM,
    NOWTEXT_MACHINE,
    NOWTEXT_LIMIT,
    NOWTEXT_WAITS
} nowtext_wait;

typedef struct nowtext_row {
    core_str_t title;
    core_str_t project;
    core_str_t kind;
    const core_str_t *folders;
    uint32_t folder_count;
    nowtext_wait waits_for;
    uint64_t number;
    uint64_t since_ms;
    uint64_t sign_ms;
    bool for_asker;
} nowtext_row;

typedef struct nowtext_list {
    const nowtext_row *rows;
    uint32_t count;
    bool unknown;
} nowtext_list;

typedef struct nowtext_question {
    uint64_t now_ms;
    uint64_t last_event;
    core_str_t project;
    core_str_t folder;
    nowtext_list trouble;
    nowtext_list work;
    nowtext_list landed;
    nowtext_list waiting;
} nowtext_question;

typedef enum nowtext_section {
    NOWTEXT_TROUBLE = 0,
    NOWTEXT_FOR_PERSON,
    NOWTEXT_AT_WORK,
    NOWTEXT_LANDED,
    NOWTEXT_OTHER,
    NOWTEXT_SECTIONS
} nowtext_section;

typedef struct nowtext_answer {
    uint32_t shown[NOWTEXT_SECTIONS];
    uint32_t left_out[NOWTEXT_SECTIONS];
    uint64_t after_now;
} nowtext_answer;

__attribute__((warn_unused_result)) bool nowtext_write(const nowtext_question *question, core_buf_t *into, nowtext_answer *answer);
__attribute__((warn_unused_result)) bool nowtext_meets(core_str_t asked, core_str_t folder);

#endif
