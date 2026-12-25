#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/mod/landing/catalog/landing_stories.h"
#include "lib/mod/landing/catalog/tests/landing_kit.h"

enum { POOL = 524288 };

static landing_kit_log stories;
static landing_kit_record record;
static unsigned char pool[POOL];
static uint32_t used;

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static bool keep(landing_kit_line *line) {
    if (record.length > POOL - used) return false;
    memcpy(pool + used, record.bytes, record.length);
    line->kind = LANDING_KIT_RECORD;
    line->number = record.number;
    line->entry = record.entry;
    line->payload = (ev_bytes){.bytes = pool + used, .len = record.length};
    used += record.length;
    return true;
}

static bool of_another_catalog(core_str_t text) {
    static const char *const names[] = {"rt.", "clock.", "proc.", "io."};
    core_str_t name;
    core_str_split_once(text, word(" "), NULL, &name);
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (core_str_starts_with(name, word(names[index]))) return true;
    }
    return false;
}

static bool read_record(core_str_t text, landing_kit_line *line) {
    core_str_t rest = text;
    if (core_str_starts_with(rest, word("> "))) rest = (core_str_t){text.ptr + 2, text.len - 2};
    if (of_another_catalog(rest)) {
        core_str_t number;
        line->kind = LANDING_KIT_OTHER;
        core_str_split_once(rest, word(" "), &number, NULL);
        return core_parse_u64(number, &line->number);
    }
    return landing_kit_read(rest, &record) && keep(line);
}

static bool read_line(core_str_t text, landing_kit_line *line) {
    line->text = text;
    line->story = stories.count == 0 ? 0 : stories.lines[stories.count - 1].story;
    if (core_str_starts_with(text, word("#")) && !core_str_starts_with(text, word("## "))) return true;
    stories.count++;
    if (core_str_starts_with(text, word("## "))) {
        line->kind = LANDING_KIT_STORY;
        line->story++;
        return true;
    }
    if (core_str_starts_with(text, word("="))) {
        line->kind = LANDING_KIT_HOLDS;
        return true;
    }
    if (!core_str_eq(text, word("empty log"))) return read_record(text, line);
    line->kind = LANDING_KIT_EMPTY;
    landing_kit_forget();
    return true;
}

const landing_kit_log *landing_kit_stories(void) {
    core_str_t line;
    core_str_t rest = {(const char *)landing_stories, landing_stories_len};
    if (stories.count != 0) return &stories;
    while (core_str_split_once(rest, word("\n"), &line, &rest)) {
        if (stories.count == LANDING_KIT_LINES || !read_line(line, &stories.lines[stories.count])) {
            stories.lines[stories.count].text = line;
            stories.lines[stories.count].kind = LANDING_KIT_NOTHING;
            break;
        }
    }
    return &stories;
}
