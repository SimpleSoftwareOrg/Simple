#include <stddef.h>

#include "lib/view/screensheet/src/screensheet_internal.h"

typedef struct screensheet_sentence {
    uint16_t reason;
    const char *words;
    const char *usual;
} screensheet_sentence;

static const screensheet_sentence screensheet_sentences[] = {
    {SCREENREASON_FORM, "This line cannot be read. One space between words, at most %m bytes. Example: move coming top .", ""},
    {SCREENREASON_WORD, "There is no instruction \"%x\" for a page. There are: move, add, close, set, size, title, undo, standard.", ""},
    {SCREENREASON_LATER, "Side by side comes later. Use \"size NAME half\" for width.", ""},
    {SCREENREASON_COUNT, "No line can be taken just now.", ""},
    {SCREENREASON_NOT_SHOWN, "\"%x\" is not on this page.", ""},
    {SCREENREASON_NO_BLOCK, "There is no block \"%x\" for you.", ""},
    {SCREENREASON_ALREADY, "\"%x\" is on this page already.", " Use move to give it another place."},
    {SCREENREASON_TARGET, "The place \"%x\" is not on this page.", ""},
    {SCREENREASON_KEY, "\"%x\" has no setting \"%k\". It has: %s.", ""},
    {SCREENREASON_VALUE, "%k of \"%x\" can be %v.", ""},
    {SCREENREASON_FULL, "This page would have more than %m blocks.", " Close one first."},
    {SCREENREASON_EMPTY, "A page needs at least one block.", ""},
    {SCREENREASON_SHEET, "This arrangement is too long to keep.", " Take back some settings first."},
    {SCREENREASON_TITLE, "A title has 1 to 40 letters and no hidden signs.", ""},
    {SCREENREASON_NO_UNDO, "There is nothing more to take back.", ""},
    {SCREENREASON_SAME, "It is so already. Nothing was changed.", ""},
    {SCREENREASON_CLUB_TITLE, "Only an owner can change the title of a page of the club.", ""},
    {SCREENREASON_PLACE, "\"%x\" cannot stand on this page.", ""},
    {SCREENREASON_NEWER, "This page holds settings of a newer version.", " Only \"undo\" and \"standard\" work just now."},
    {SCREENREASON_CLOSED, "This page keeps at most %m closed blocks.", " Add one of them again first."},
    {SCREENREASON_ADDED, "This page keeps at most %m added blocks.", " Close one of them first."},
    {SCREENREASON_SETS, "This page keeps at most %m settings of your own.", " Set one of them to standard first."},
    {SCREENREASON_SIZES, "This page keeps at most %m widths of your own.", " Set one of them to standard first."},
};

static const char *const screensheet_other_ways[] = {
    [SCREENSHEET_WAY_CLOSE] = " Close a block first.",
    [SCREENSHEET_WAY_STANDARD] = " Send \"standard\" to begin again.",
    [SCREENSHEET_WAY_ONLY_STANDARD] = " Only \"standard\" works just now.",
    [SCREENSHEET_WAY_ONLY_UNDO] = " Only \"undo\" works just now.",
    [SCREENSHEET_WAY_NONE] = "",
};

static void screensheet_say_choices(const screenblock_setting *setting, core_buf_t *text) {
    for (uint8_t index = 0; index < setting->choice_count; index++) {
        core_buf_put_str(text, core_str_from_cstr(setting->choices[index]));
        core_buf_put_str(text, core_str_from_cstr(", "));
    }
    core_buf_put_str(text, core_str_from_cstr("standard"));
}

static void screensheet_say_values(const screenblock_setting *setting, core_buf_t *text) {
    if (setting == NULL) return;
    if (setting->kind != SCREENBLOCK_NUMBER) {
        screensheet_say_choices(setting, text);
        return;
    }
    core_buf_put_u64(text, setting->least);
    core_buf_put_str(text, core_str_from_cstr(" to "));
    core_buf_put_u64(text, setting->most);
    if (setting->step > 1) {
        core_buf_put_str(text, core_str_from_cstr(" in steps of "));
        core_buf_put_u64(text, setting->step);
    }
}

static void screensheet_say_keys(const screenblock_row *row, core_buf_t *text) {
    if (row == NULL || row->setting_count == 0) {
        core_buf_put_str(text, core_str_from_cstr("none"));
        return;
    }
    for (uint8_t index = 0; index < row->setting_count; index++) {
        if (index > 0) core_buf_put_str(text, core_str_from_cstr(", "));
        core_buf_put_str(text, core_str_from_cstr(row->settings[index].key));
    }
}

static void screensheet_say_part(const screensheet_fault *fault, char part, core_buf_t *text) {
    if (part == 'x') core_buf_put_str(text, fault->name);
    if (part == 'k') core_buf_put_str(text, fault->key);
    if (part == 'm') core_buf_put_u64(text, fault->most);
    if (part == 's') screensheet_say_keys(fault->row, text);
    if (part == 'v') screensheet_say_values(fault->setting, text);
}

static void screensheet_say(const screensheet_fault *fault, const char *words, core_buf_t *text) {
    for (size_t index = 0; words[index] != '\0'; index++) {
        if (words[index] != '%') {
            core_buf_put_char(text, words[index]);
            continue;
        }
        index++;
        screensheet_say_part(fault, words[index], text);
    }
}

bool screensheet_says(const screensheet_fault *fault, core_buf_t *text) {
    size_t start = core_buf_len(text);
    for (size_t index = 0; index < sizeof screensheet_sentences / sizeof screensheet_sentences[0]; index++) {
        if (screensheet_sentences[index].reason != fault->reason) continue;
        bool is_usual = fault->way == SCREENSHEET_WAY_USUAL || fault->way > SCREENSHEET_WAY_NONE;
        screensheet_say(fault, screensheet_sentences[index].words, text);
        core_buf_put_str(text, core_str_from_cstr(is_usual ? screensheet_sentences[index].usual : screensheet_other_ways[fault->way]));
        if (!core_buf_overflow(text)) return true;
        core_buf_truncate(text, start);
        return false;
    }
    return false;
}
