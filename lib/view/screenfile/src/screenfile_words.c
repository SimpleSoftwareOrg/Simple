#include <stddef.h>

#include "lib/view/screenfile/src/screenfile_internal.h"

static const char words_keys[] = "name area calm one many more";

static const char *words_or(const char *word, const char *other) {
    return word[0] == '\0' ? other : word;
}

static const char *words_get(screenfile_work *work, const json_value_t *given, const char *key) {
    return screenfile_word(work, given, (screenfile_field){.key = key, .most = SCREENFILE_WORDS_BYTES});
}

static void words_given(screenfile_work *work, const json_value_t *given, const char *title, pageblocks_words *words) {
    screenfile_keys(work, given, words_keys);
    words->name = words_or(words_get(work, given, "name"), title);
    words->area = words_or(words_get(work, given, "area"), "this");
    words->calm = words_or(words_get(work, given, "calm"), "Nothing here now.");
    words->one = words_or(words_get(work, given, "one"), "line");
    words->many = words_or(words_get(work, given, "many"), "lines");
    words->more = words_or(words_get(work, given, "more"), NULL);
}

static bool words_one_row(const json_value_t *source) {
    uint64_t most = 0;
    return json_get_u64(screenfile_get(source, "rows"), &most) && most == 1;
}

static void words_of(screenfile_work *work, const json_value_t *source, uint32_t place, screenfile_block *block) {
    const screenfile_program *program = work->desk->program;
    const json_value_t *given = screenfile_get(source, "words");
    const pageblocks_words *built = given != NULL || program->words == NULL ? NULL : program->words(block->row.name, place);
    pageblocks_words *words = &block->words[place];
    bool one = words_one_row(source);
    *words = (pageblocks_words){.name = block->row.title, .area = "this", .calm = "Nothing here now.", .one = "line", .many = "lines"};
    if (built != NULL) *words = *built;
    if (given != NULL) words_given(work, given, block->row.title, words);
    block->own_words = block->own_words || given != NULL;
    if (one) {
        words->one = NULL;
        words->many = NULL;
    } else if (words->many == NULL) {
        words->one = "line";
        words->many = "lines";
    }
}

void screenfile_words(screenfile_work *work, const json_value_t *root, screenfile_block *block) {
    const json_value_t *join = screenfile_get(root, "join");
    const json_value_t *list = screenfile_get(root, "sources");
    if (join != NULL) {
        words_of(work, join, 0, block);
        return;
    }
    for (uint32_t place = 0; place < block->drawn.source_count; place++) {
        screenfile_at(work, "sources", place);
        words_of(work, json_at(list, place), place, block);
    }
    screenfile_at(work, "", 0);
}
