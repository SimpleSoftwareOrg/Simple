#ifndef LIB_VIEW_SCREENBLOCK_SCREENBLOCK_H
#define LIB_VIEW_SCREENBLOCK_SCREENBLOCK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { SCREENBLOCK_TERMS = 3, SCREENBLOCK_SAYS_BYTES = 80, SCREENBLOCK_LEADS_BYTES = 60, SCREENBLOCK_PAGE_MOST = 12, SCREENBLOCK_MENU_MOST = 40 };
enum { SCREENBLOCK_BASIC = 1, SCREENBLOCK_OWN = 2, SCREENBLOCK_OWNER = 3, SCREENBLOCK_AREA = 4 };
enum { SCREENBLOCK_ALL = 1, SCREENBLOCK_ANY = 2 };
enum { SCREENBLOCK_SEE = 1, SCREENBLOCK_CHANGE = 2 };
enum { SCREENBLOCK_NUMBER = 1, SCREENBLOCK_CHOICE = 2, SCREENBLOCK_FROM_READ = 3 };

typedef struct screenblock_term {
    uint16_t area;
    uint8_t level;
    uint8_t reserved;
} screenblock_term;

typedef struct screenblock_need {
    uint8_t kind;
    uint8_t rule;
    uint8_t term_count;
    uint8_t reserved;
    screenblock_term terms[SCREENBLOCK_TERMS];
} screenblock_need;

typedef struct screenblock_weight {
    uint16_t parts;
    uint16_t kept;
    uint16_t drawn;
    uint16_t reserved;
} screenblock_weight;

typedef struct screenblock_setting {
    const char *key;
    const char *title;
    const char *counting_word;
    const char *first;
    const char *const *choices;
    const char *read;
    uint32_t least;
    uint32_t most;
    uint32_t step;
    uint8_t kind;
    uint8_t choice_count;
    uint16_t reserved;
} screenblock_setting;

typedef struct screenblock_row {
    const char *name;
    const char *title;
    const char *says;
    const char *const *pages;
    const char *needs_place;
    const screenblock_setting *settings;
    const char *leads[2];
    screenblock_need need;
    screenblock_weight weight;
    uint16_t number;
    uint16_t since;
    uint8_t reads;
    uint8_t page_count;
    uint8_t setting_count;
    bool self_titled;
    bool quiet;
    bool card;
    bool beside;
    bool aside;
    bool broad;
    uint8_t reserved[3];
} screenblock_row;

typedef struct screenblock_page {
    const char *name;
    const char *title;
    const char *sheet;
    screenblock_need need;
    uint16_t since;
    uint16_t most;
    uint8_t reserved[4];
} screenblock_page;

typedef struct screenblock_rename {
    const char *old_name;
    const char *new_name;
    uint16_t since;
    uint8_t reserved[6];
} screenblock_rename;

typedef struct screenblock_gone {
    const char *name;
    const char *title;
} screenblock_gone;

typedef struct screenblock_table {
    const screenblock_row *rows;
    const screenblock_page *pages;
    const screenblock_rename *renames;
    const screenblock_gone *gone;
    size_t row_count;
    size_t page_count;
    size_t rename_count;
    size_t gone_count;
    screenblock_weight most;
    screenblock_weight frame;
} screenblock_table;

#endif
