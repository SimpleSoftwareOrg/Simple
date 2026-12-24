#include "lib/view/findlist/src/findlist_internal.h"

static bool match_inside(uint32_t letter) { return letter != FINDLIST_END && letter != FINDLIST_SPACE; }

bool findlist_word(findlist_letters *letters) {
    while (letters->letter == FINDLIST_SPACE) findlist_step(letters);
    return letters->letter != FINDLIST_END;
}

bool findlist_next_word(findlist_letters *letters) {
    while (match_inside(letters->letter)) findlist_step(letters);
    return findlist_word(letters);
}

static bool match_begins(findlist_letters typed, findlist_letters word, bool whole) {
    while (match_inside(typed.letter) && typed.letter == word.letter) {
        findlist_step(&typed);
        findlist_step(&word);
    }
    return !match_inside(typed.letter) && (!whole || !match_inside(word.letter));
}

static uint32_t match_read(findlist_asked *asked, core_str_t text, uint32_t seen) {
    findlist_letters letters = findlist_open(text);
    uint32_t twig = FINDLIST_ROOT;
    while (letters.letter != FINDLIST_END && seen != asked->words) {
        twig = letters.letter == FINDLIST_SPACE ? (uint32_t)FINDLIST_ROOT : findlist_below(asked, twig, letters.letter);
        seen |= asked->twigs[twig].word;
        asked->read++;
        findlist_step(&letters);
    }
    return seen;
}

static bool match_every(findlist_asked *asked, core_str_t title, core_str_t words) {
    return asked->words != 0 && match_read(asked, words, match_read(asked, title, 0)) == asked->words;
}

static bool match_title(findlist_letters typed, findlist_letters title) {
    bool typed_more = true;
    bool title_more = true;
    while (typed_more && title_more) {
        if (!match_begins(typed, title, true)) return false;
        typed_more = findlist_next_word(&typed);
        title_more = findlist_next_word(&title);
    }
    return typed_more == title_more;
}

findlist_match findlist_matches(findlist_asked *asked, core_str_t title, core_str_t words) {
    if (!match_every(asked, title, words)) return FINDLIST_NO_MATCH;
    findlist_letters typed = findlist_open(asked->typed);
    findlist_letters first = findlist_open(title);
    if (!findlist_word(&typed) || !findlist_word(&first) || !match_begins(typed, first, false)) return FINDLIST_OTHER_WORD;
    return match_title(typed, first) ? FINDLIST_WHOLE_TITLE : FINDLIST_FIRST_WORD;
}
