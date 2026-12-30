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

__attribute__((warn_unused_result)) findlist_letters findlist_open(core_str_t text);
void findlist_step(findlist_letters *letters);

__attribute__((warn_unused_result)) bool findlist_word(findlist_letters *letters);
__attribute__((warn_unused_result)) bool findlist_next_word(findlist_letters *letters);
void findlist_ask_for(findlist_asked *asked, core_str_t typed);
__attribute__((warn_unused_result)) uint32_t findlist_below(const findlist_asked *asked, uint32_t twig, uint32_t letter);
__attribute__((warn_unused_result)) findlist_match findlist_matches(findlist_asked *asked, core_str_t title, core_str_t words);

__attribute__((warn_unused_result)) bool findlist_fits(const findlist_lists *lists);
__attribute__((warn_unused_result)) size_t findlist_count(const findlist_lists *lists, uint32_t source);
__attribute__((warn_unused_result)) findlist_place findlist_at(const findlist_lists *lists, findlist_spot spot);
__attribute__((warn_unused_result)) findlist_answer findlist_ask(const findlist_lists *lists, findlist_spot spot);
__attribute__((warn_unused_result)) bool findlist_is_key(core_str_t key, uint32_t source, core_str_t name);
__attribute__((warn_unused_result)) bool findlist_look_up(const findlist_lists *lists, core_str_t key, findlist_spot *spot);

#endif
