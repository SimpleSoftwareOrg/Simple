#ifndef LIB_VIEW_FINDLIST_SRC_FINDLIST_INTERNAL_H
#define LIB_VIEW_FINDLIST_SRC_FINDLIST_INTERNAL_H

#include "lib/view/findlist/findlist.h"

enum { FINDLIST_END = 0, FINDLIST_SPACE = ' ' };

enum { FINDLIST_NOWHERE = 0, FINDLIST_ROOT = 1 };

typedef enum { FINDLIST_NO_MATCH = 0, FINDLIST_WHOLE_TITLE, FINDLIST_FIRST_WORD, FINDLIST_OTHER_WORD } findlist_match;

typedef struct findlist_letters {
    core_str_t text;
    size_t offset;
    uint32_t letter;
    uint32_t second;
} findlist_letters;

typedef struct findlist_spot {
    uint32_t source;
    uint32_t number;
} findlist_spot;

findlist_letters findlist_open(core_str_t text);
void findlist_step(findlist_letters *letters);

bool findlist_word(findlist_letters *letters);
bool findlist_next_word(findlist_letters *letters);
void findlist_ask_for(findlist_asked *asked, core_str_t typed);
uint32_t findlist_below(const findlist_asked *asked, uint32_t twig, uint32_t letter);
findlist_match findlist_matches(findlist_asked *asked, core_str_t title, core_str_t words);

bool findlist_fits(const findlist_lists *lists);
size_t findlist_count(const findlist_lists *lists, uint32_t source);
findlist_place findlist_at(const findlist_lists *lists, findlist_spot spot);
findlist_answer findlist_ask(const findlist_lists *lists, findlist_spot spot);
bool findlist_is_key(core_str_t key, uint32_t source, core_str_t name);
bool findlist_look_up(const findlist_lists *lists, core_str_t key, findlist_spot *spot);

#endif
