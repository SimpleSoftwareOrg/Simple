#include <string.h>

#include "apps/factory/panels/panel/panel.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { WORDS_DELETE = 0x7F };

static const char words_dots[] = "\xe2\x80\xa6";

typedef struct words_sign {
    core_str_t shown;
    size_t bytes;
} words_sign;

static words_sign words_next(core_str_t text, size_t place) {
    const unsigned char *signs = (const unsigned char *)text.ptr;
    size_t bytes = json_utf8_seq_len(signs + place, text.len - place);
    if (bytes == 0) return (words_sign){.shown = core_str_from_cstr("?"), .bytes = 1};
    if (signs[place] < ' ' || signs[place] == WORDS_DELETE) return (words_sign){.shown = core_str_from_cstr(" "), .bytes = 1};
    if (json_utf8_hidden(signs + place, bytes) && !json_utf8_in_emoji(signs, text.len, place)) {
        return (words_sign){.shown = core_str_from_cstr("?"), .bytes = bytes};
    }
    return (words_sign){.shown = {.ptr = text.ptr + place, .len = bytes}, .bytes = bytes};
}

static words_sign words_next_line(core_str_t text, size_t place) {
    if (text.ptr[place] == '\n' || text.ptr[place] == '\t') return (words_sign){.shown = {.ptr = text.ptr + place, .len = 1}, .bytes = 1};
    return words_next(text, place);
}

uint32_t panel_text_set(char *room, uint32_t room_bytes, core_str_t text) {
    uint32_t used = 0;
    size_t place = 0;
    while (place < text.len) {
        words_sign sign = words_next_line(text, place);
        if (sign.shown.len > room_bytes - used) break;
        memcpy(room + used, sign.shown.ptr, sign.shown.len);
        used += core_at_most_u32(sign.shown.len, room_bytes - used);
        place += sign.bytes;
    }
    return used;
}

static void words_clean(core_buf_t *line, core_str_t text, size_t most) {
    size_t keep = 0;
    size_t place = 0;
    while (place < text.len) {
        words_sign sign = words_next(text, place);
        size_t used = core_buf_len(line) + sign.shown.len;
        if (used > most) {
            core_buf_truncate(line, keep);
            core_buf_put_str(line, core_str_from_cstr(words_dots));
            return;
        }
        core_buf_put_str(line, sign.shown);
        if (used + sizeof words_dots - 1 <= most) keep = used;
        place += sign.bytes;
    }
}

void panel_words_set(panel_words *words, core_str_t text) {
    core_buf_t line;
    memset(words, 0, sizeof *words);
    if (!core_buf_init(&line, words->text, sizeof words->text)) return;
    words_clean(&line, text, PANEL_WORDS_MOST);
    words->bytes = core_at_most_u8(core_buf_len(&line), PANEL_WORDS_MOST);
}

core_str_t panel_words_str(const panel_words *words) {
    size_t bytes = words->bytes < PANEL_WORDS_MOST ? words->bytes : PANEL_WORDS_MOST;
    return (core_str_t){.ptr = words->text, .len = bytes};
}

void panel_says_set(panel_says *says, core_str_t text) {
    core_buf_t line;
    memset(says, 0, sizeof *says);
    if (!core_buf_init(&line, says->text, sizeof says->text)) return;
    words_clean(&line, text, PANEL_SAYS_MOST);
    says->bytes = core_at_most_u8(core_buf_len(&line), PANEL_SAYS_MOST);
}

core_str_t panel_says_str(const panel_says *says) {
    size_t bytes = says->bytes < PANEL_SAYS_MOST ? says->bytes : PANEL_SAYS_MOST;
    return (core_str_t){.ptr = says->text, .len = bytes};
}

bool panel_project_set(panel_project *project, uint32_t number, core_str_t name) {
    core_buf_t line;
    memset(project, 0, sizeof *project);
    if (number == 0 || name.len == 0 || !core_buf_init(&line, project->name, sizeof project->name)) return false;
    words_clean(&line, name, PANEL_PROJECT_MOST);
    project->number = number;
    project->bytes = core_at_most_u8(core_buf_len(&line), PANEL_PROJECT_MOST);
    return true;
}

panel_project panel_project_of(uint32_t number, core_str_t name) {
    panel_project project;
    return panel_project_set(&project, number, name) ? project : (panel_project){0};
}

core_str_t panel_project_str(const panel_project *project) {
    size_t bytes = project->bytes < PANEL_PROJECT_MOST ? project->bytes : PANEL_PROJECT_MOST;
    if (project->number == 0 || bytes == 0) return core_str_from_cstr("project not known");
    return (core_str_t){.ptr = project->name, .len = bytes};
}
