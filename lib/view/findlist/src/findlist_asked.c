#include "lib/view/findlist/src/findlist_internal.h"

uint32_t findlist_below(const findlist_asked *asked, uint32_t twig, uint32_t letter) {
    uint32_t next = asked->twigs[twig].below;
    while (next != FINDLIST_NOWHERE && asked->twigs[next].letter != letter) next = asked->twigs[next].beside;
    return next;
}

static uint32_t asked_grow(findlist_asked *asked, uint32_t twig, uint32_t letter) {
    uint32_t next = findlist_below(asked, twig, letter);
    if (next != FINDLIST_NOWHERE) return next;
    next = asked->count;
    asked->twigs[next] = (findlist_twig){.letter = letter, .beside = asked->twigs[twig].below};
    asked->twigs[twig].below = next;
    asked->count++;
    return next;
}

static void asked_add(findlist_asked *asked, findlist_letters letters, uint32_t word) {
    uint32_t twig = FINDLIST_ROOT;
    while (letters.letter != FINDLIST_END && letters.letter != FINDLIST_SPACE) {
        twig = asked_grow(asked, twig, letters.letter);
        findlist_step(&letters);
    }
    asked->twigs[twig].word = word;
}

void findlist_ask_for(findlist_asked *asked, core_str_t typed) {
    findlist_letters letters = findlist_open(typed);
    uint32_t count = 0;
    asked->twigs[FINDLIST_NOWHERE] = (findlist_twig){0};
    asked->twigs[FINDLIST_ROOT] = (findlist_twig){0};
    asked->typed = typed;
    asked->count = FINDLIST_ROOT + 1;
    asked->words = 0;
    asked->read = 0;
    if (typed.len > FINDLIST_TYPED_MAX) return;
    bool more = findlist_word(&letters);
    for (; more && count < FINDLIST_WORDS_MAX; count++) {
        asked_add(asked, letters, 1u << count);
        more = findlist_next_word(&letters);
    }
    if (more) return;
    for (uint32_t twig = 0; twig < asked->count; twig++) asked->words |= asked->twigs[twig].word;
}
