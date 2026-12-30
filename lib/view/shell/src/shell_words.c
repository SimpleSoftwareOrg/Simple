#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/shell/src/shell_internal.h"

typedef struct words_verb {
    const char *start;
    const char *words;
} words_verb;

core_str_t shell_str(const char *text) {
    return core_str_from_cstr(text);
}

bool shell_is(core_str_t text, const char *other) {
    return core_str_eq(text, shell_str(other));
}

static size_t words_step(core_str_t text, size_t place, bool *shown) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t size = json_utf8_seq_len(bytes + place, text.len - place);
    if (size == 1) *shown = !core_ascii_control(bytes[place]);
    else *shown = size > 1 && (!json_utf8_hidden(bytes + place, size) || json_utf8_in_emoji(bytes, text.len, place));
    return size == 0 ? 1 : size;
}

void shell_put_clean(core_buf_t *words, core_str_t text, size_t most) {
    size_t place = 0;
    while (place < text.len) {
        bool shown = false;
        size_t size = words_step(text, place, &shown);
        if (place + size > most) break;
        if (shown) core_buf_put(words, text.ptr + place, size);
        else core_buf_put_char(words, ' ');
        place += size;
    }
    if (place < text.len) core_buf_put_str(words, shell_str("..."));
}

bool shell_is_name(core_str_t name) {
    size_t place = 0;
    bool shown = core_str_trim(name).len == name.len && name.len > 0 && name.len <= SHELL_NAME_MAX;
    while (shown && place < name.len) place += words_step(name, place, &shown);
    return shown;
}

static bool words_is_letter(unsigned char sign) {
    return sign >= (unsigned char)'a' && sign <= (unsigned char)'z';
}

bool shell_is_key(core_str_t key) {
    if (key.len == 0 || key.len > SHELL_KEY_MAX || !words_is_letter((unsigned char)key.ptr[0])) return false;
    for (size_t index = 1; index < key.len; index++) {
        unsigned char sign = (unsigned char)key.ptr[index];
        if (!words_is_letter(sign) && !(sign >= (unsigned char)'0' && sign <= (unsigned char)'9') && sign != (unsigned char)'_') return false;
    }
    return true;
}

static void words_count(core_buf_t *words, uint32_t count, const char *text) {
    if (count == 0) return;
    if (core_buf_len(words) > 0) core_buf_put_str(words, shell_str(", "));
    core_buf_put_u64(words, count);
    core_buf_put_str(words, shell_str(text));
}

static uint32_t words_sources(const shell_page *page, shell_state state) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < page->source_count; index++) count += page->sources[index].state == state ? 1 : 0;
    return count;
}

static uint32_t words_broken(const shell_page *page) {
    uint32_t count = words_sources(page, SHELL_BROKEN);
    if (count > 0) return count;
    for (uint32_t index = 0; index < page->entry_count; index++) count += page->entries[index].broken > 0 ? 1 : 0;
    if (count == 0 && page->alarm.len > 0) return 1;
    return count;
}

void shell_sentence(const shell_page *page, core_buf_t *words) {
    uint32_t broken = words_broken(page);
    uint32_t stuck = words_sources(page, SHELL_STUCK);
    uint32_t well = words_sources(page, SHELL_WELL);
    uint32_t silent = page->source_count - words_sources(page, SHELL_BROKEN) - stuck - well;
    words_count(words, broken, " broken");
    words_count(words, stuck, " stuck");
    words_count(words, silent, " without news");
    if (page->source_count == 0) core_buf_put_str(words, shell_str(broken > 0 ? ", nothing else is known" : "Not known yet"));
    else if (broken + stuck + silent == 0) core_buf_put_str(words, shell_str("Nothing is broken"));
}

static const words_verb words_verbs[] = {
    {"add ", "adding "}, {"close ", "closing "}, {"move ", "moving "}, {"tile ", "the width of "}, {"tiles ", "the form of "},
    {"tabs ", "the form of "}, {"phone ", "the place on the phone of "}, {"share ", "a width"}, {"side ", "a side"}, {"standard", "the standard"},
};

static core_str_t words_title(const panels_page *panels, core_str_t name) {
    for (uint32_t row = 0; row < panels->row_count; row++) {
        if (shell_is(name, panels->rows[row].name)) return shell_str(panels->rows[row].title);
    }
    return name;
}

static void words_undone(const shell_page *page, core_buf_t *words) {
    core_str_t line = shell_str(page->screens->said_line);
    core_str_t rest = {0};
    core_buf_put_str(words, shell_str("Undone: "));
    for (size_t row = 0; row < sizeof words_verbs / sizeof *words_verbs; row++) {
        const words_verb *verb = &words_verbs[row];
        if (!core_str_starts_with(line, shell_str(verb->start))) continue;
        core_buf_put_str(words, shell_str(verb->words));
        core_str_halve(line, shell_str(" "), NULL, &rest);
        core_str_halve(rest, shell_str(" "), &rest, NULL);
        if (verb->words[shell_str(verb->words).len - 1] == ' ') shell_put_clean(words, words_title(page->panels, rest), SHELL_LABEL_MAX);
        return;
    }
    core_buf_put_str(words, shell_str("the last change"));
}

void shell_said_words(const shell_page *page, core_buf_t *words) {
    core_str_t line = shell_str(page->screens->said_line);
    shell_said said = page->screens->said;
    if (said == SHELL_SAID_UNDONE) words_undone(page, words);
    if (said == SHELL_SAID_STANDARD) core_buf_put_str(words, shell_str("This screen has the standard layout. Undo brings yours back."));
    if (said == SHELL_SAID_CLOSED || said == SHELL_SAID_BACK) {
        core_buf_put_str(words, shell_str(said == SHELL_SAID_CLOSED ? "Closed the screen " : "Back again: the screen "));
        core_buf_put_str(words, line);
        if (said == SHELL_SAID_CLOSED) core_buf_put_str(words, shell_str(". Undo brings it back."));
    }
}
