#ifndef APPS_FACTORY_PANELS_PANEL_PANEL_H
#define APPS_FACTORY_PANELS_PANEL_PANEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    PANEL_NAMES = 10,
    PANEL_NAME_MOST = 9,
    PANEL_PROJECT_MOST = 48,
    PANEL_WORDS_MOST = 120,
    PANEL_SAYS_MOST = 200,
    PANEL_SENTENCE_MOST = 80,
    PANEL_WHERE_MOST = 120
};

enum { PANEL_SCOPE_NOT_SAID = 0, PANEL_SCOPE_ONE = 1, PANEL_SCOPE_EVERY = 2 };

typedef enum panel_news { PANEL_NOT_KNOWN = 0, PANEL_OLD, PANEL_EMPTY, PANEL_THERE } panel_news;

typedef enum panel_state {
    PANEL_IS_UNKNOWN = 0,
    PANEL_IS_AT_WORK,
    PANEL_IS_WAITING_PLACE,
    PANEL_IS_WAITING_ANSWER,
    PANEL_IS_NEEDS_YOU,
    PANEL_IS_STUCK,
    PANEL_IS_FAILED,
    PANEL_IS_LIVE_SOME,
    PANEL_IS_LIVE_YOU,
    PANEL_IS_DONE,
    PANEL_IS_TOO_FAST,
    PANEL_IS_TOO_SLOW,
    PANEL_STATES
} panel_state;

typedef struct panel_words {
    uint8_t bytes;
    char text[PANEL_WORDS_MOST + 7];
} panel_words;

typedef struct panel_says {
    uint8_t bytes;
    char text[PANEL_SAYS_MOST + 7];
} panel_says;

typedef struct panel_project {
    uint32_t number;
    uint8_t bytes;
    char name[PANEL_PROJECT_MOST + 3];
} panel_project;

typedef struct panel_head {
    uint64_t now_s;
    uint64_t heard_s;
    uint64_t good_for_s;
    uint64_t since_s;
    panel_project project;
    uint32_t total;
    uint8_t scope;
    bool plain;
    uint8_t reserved[2];
} panel_head;

typedef struct panel_row {
    const char *name;
    const char *title;
    const char *empty;
    const char *unknown;
    const char *one;
    const char *many;
    uint32_t facts_bytes;
    uint8_t reserved[4];
} panel_row;

__attribute__((warn_unused_result)) const panel_row *panel_at(uint32_t index);
__attribute__((warn_unused_result)) const panel_row *panel_find(core_str_t name);

__attribute__((warn_unused_result)) bool panel_sound(const panel_head *head);
__attribute__((warn_unused_result)) panel_news panel_news_of(const panel_head *head);
__attribute__((warn_unused_result)) uint64_t panel_age_s(const panel_head *head, uint64_t since_s);

void panel_words_set(panel_words *words, core_str_t text);
void panel_says_set(panel_says *says, core_str_t text);
__attribute__((warn_unused_result)) core_str_t panel_says_str(const panel_says *says);
__attribute__((warn_unused_result)) uint32_t panel_text_set(char *room, uint32_t room_bytes, core_str_t text);
__attribute__((warn_unused_result)) core_str_t panel_words_str(const panel_words *words);
__attribute__((warn_unused_result)) panel_project panel_project_of(uint32_t number, core_str_t name);
__attribute__((warn_unused_result)) bool panel_project_set(panel_project *project, uint32_t number, core_str_t name);
__attribute__((warn_unused_result)) core_str_t panel_project_str(const panel_project *project);

void panel_put_age(core_buf_t *line, uint64_t age_s);
void panel_put_sentence(core_buf_t *line, const panel_row *row, const panel_head *head);
void panel_put_where(core_buf_t *line, const panel_head *head);
void panel_put_second(core_buf_t *line, const panel_project *project, const char *thing, uint64_t number);

#endif
