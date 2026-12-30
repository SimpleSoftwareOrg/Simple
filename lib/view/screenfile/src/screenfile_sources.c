#include <stddef.h>

#include "lib/base/core/narrow.h"
#include "lib/view/screenfile/src/screenfile_internal.h"

enum { SOURCES_ALSO_MOST = 24, SOURCES_READ_BYTES = 64, SOURCES_COLUMN_BYTES = 128, SOURCES_FROM_WORDS = 3, SOURCES_COLUMN_AT = 2, SOURCES_GIVEN_WORDS = 2 };

static const char sources_keys[] = "name read arguments rows from given also only extra words";
static const char sources_join_keys[] = "header fill table name read rows words";

const face_look *screenfile_look_of(const screenfile_program *program, core_str_t read) {
    for (size_t index = 0; index < program->look_count; index++) {
        if (core_str_eq(core_str_from_cstr(program->looks[index]->read), read)) return program->looks[index];
    }
    return NULL;
}

static bool sources_words(const json_value_t *entry, size_t wanted) {
    if (json_type(entry) != JSON_ARRAY || json_len(entry) != wanted) return false;
    for (size_t index = 0; index < wanted; index++) {
        core_str_t word = screenfile_text(json_at(entry, index));
        if (word.len == 0 || word.len > SOURCES_COLUMN_BYTES) return false;
    }
    return true;
}

static void sources_from(screenfile_work *work, const json_value_t *given, face_source *source) {
    const json_value_t *list = screenfile_list(work, given, "from", PAGEBLOCKS_HANDED);
    size_t count = json_len(list);
    if (count == 0) return;
    face_from *from = screenfile_room(work, count * sizeof *from, _Alignof(face_from));
    if (from == NULL) return;
    for (size_t index = 0; index < count; index++) {
        const json_value_t *entry = json_at(list, index);
        if (!sources_words(entry, SOURCES_FROM_WORDS)) {
            screenfile_say(work, "from", "holds lists of three words: argument, source, column.");
            return;
        }
        from[index].argument = screenfile_kept(work, screenfile_text(json_at(entry, 0)));
        from[index].source = screenfile_kept(work, screenfile_text(json_at(entry, 1)));
        from[index].column = screenfile_kept(work, screenfile_text(json_at(entry, SOURCES_COLUMN_AT)));
    }
    source->from = from;
    source->from_count = core_at_most_u16(count, PAGEBLOCKS_HANDED);
}

static const char *sources_fixed(screenfile_work *work, const json_value_t *value) {
    char digits[SCREENDOC_ARGUMENT_BYTES];
    core_buf_t number;
    int64_t whole = 0;
    core_str_t text = screenfile_text(value);
    if (text.len > 0 && text.len <= SCREENDOC_ARGUMENT_BYTES) return screenfile_kept(work, text);
    if (!json_get_i64(value, &whole) || !core_buf_init(&number, digits, sizeof digits) || !json_write(&number, value)) {
        screenfile_say(work, "arguments", "of a block with a 'join' are whole numbers or words.");
        return "";
    }
    return screenfile_kept(work, core_buf_str(&number));
}

static bool sources_handed(screenfile_work *work, const json_value_t *pair, face_given *value) {
    if (!sources_words(pair, SOURCES_GIVEN_WORDS)) {
        screenfile_say(work, "given", "holds lists of two words: argument, name of the value.");
        return false;
    }
    value->argument = screenfile_kept(work, screenfile_text(json_at(pair, 0)));
    value->parameter = screenfile_kept(work, screenfile_text(json_at(pair, 1)));
    return true;
}

static bool sources_values(screenfile_work *work, const json_value_t *asked, const json_value_t *fixed, face_given *values) {
    const size_t first = json_len(asked);
    for (size_t index = 0; index < first; index++) {
        if (!sources_handed(work, json_at(asked, index), &values[index])) return false;
    }
    for (size_t index = 0; json_type(fixed) == JSON_OBJECT && index < json_len(fixed); index++) {
        values[first + index].argument = screenfile_kept(work, json_key_at(fixed, index));
        values[first + index].fixed = sources_fixed(work, json_at(fixed, index));
    }
    return true;
}

static void sources_given(screenfile_work *work, const json_value_t *given, face_source *source) {
    const json_value_t *asked = screenfile_list(work, given, "given", PAGEBLOCKS_GIVEN);
    const json_value_t *fixed = screenfile_get(given, "arguments");
    size_t count = json_len(asked) + (json_type(fixed) == JSON_OBJECT ? json_len(fixed) : 0);
    if (count == 0) return;
    if (count > PAGEBLOCKS_GIVEN) {
        screenfile_say(work, "given", "and 'arguments' hold more than 8 values.");
        return;
    }
    face_given *values = screenfile_room(work, count * sizeof *values, _Alignof(face_given));
    if (values == NULL || !sources_values(work, asked, fixed, values)) return;
    source->given = values;
    source->given_count = core_at_most_u16(count, PAGEBLOCKS_GIVEN);
}

static void sources_also(screenfile_work *work, const json_value_t *given, face_source *source) {
    const json_value_t *list = screenfile_list(work, given, "also", SOURCES_ALSO_MOST);
    size_t count = json_len(list);
    if (count == 0) return;
    const char **also = screenfile_room(work, count * sizeof *also, _Alignof(const char *));
    if (also == NULL) return;
    for (size_t index = 0; index < count; index++) {
        also[index] = screenfile_kept(work, screenfile_text(json_at(list, index)));
        if (also[index][0] == '\0') screenfile_say(work, "also", "holds names of columns.");
    }
    source->also = also;
    source->also_count = core_at_most_u16(count, SOURCES_ALSO_MOST);
}

static void sources_one(screenfile_work *work, const json_value_t *given, bool joined, face_source *source) {
    screenfile_keys(work, given, sources_keys);
    source->name = screenfile_word(work, given, (screenfile_field){.key = "name", .most = SCREENFILE_NAME_BYTES, .needed = true});
    source->look = screenfile_look_of(work->desk->program, screenfile_text(screenfile_get(given, "read")));
    source->only = screenfile_flag(work, given, "only");
    source->extra = screenfile_flag(work, given, "extra");
    if (core_str_eq(core_str_from_cstr(source->name), core_str_from_cstr("page"))) screenfile_say(work, "name", "\"page\" is kept for the page itself.");
    if (source->look == NULL) screenfile_say(work, "read", "is no read of this program.");
    if (!joined && screenfile_get(given, "given") != NULL) screenfile_say(work, "given", "is only for a block with a 'join'.");
    if (screenfile_count(work, given, "rows", SCREENDOC_ROWS_MAX) == 0 && screenfile_get(given, "rows") != NULL) screenfile_say(work, "rows", "is at least 1.");
    sources_from(work, given, source);
    if (joined) sources_given(work, given, source);
    sources_also(work, given, source);
}

static void sources_extras(screenfile_work *work, const face_source *sources, size_t count, bool joined) {
    for (size_t index = 0; index < count; index++) {
        if (sources[index].extra && (!joined || index == 0)) {
            screenfile_say(work, "sources", "an 'extra' one stands in a block with a 'join', and not first.");
            return;
        }
    }
}

static void sources_join(screenfile_work *work, const json_value_t *join, screenfile_block *block) {
    const screenfile_program *program = work->desk->program;
    core_str_t read = screenfile_text(screenfile_get(join, "read"));
    if (join == NULL) return;
    screenfile_at(work, "", 0);
    screenfile_keys(work, join, sources_join_keys);
    if (screenfile_count(work, join, "rows", SCREENDOC_ROWS_MAX) == 0 && !work->good) return;
    for (size_t index = 0; index < program->join_count; index++) {
        if (!core_str_eq(core_str_from_cstr(program->joins[index].read), read)) continue;
        block->drawn.join = program->joins[index].fill;
        block->drawn.joined = program->joins[index].table;
        return;
    }
    screenfile_say(work, "join.read", "is no join of this program.");
}

void screenfile_sources(screenfile_work *work, const json_value_t *root, screenfile_block *block) {
    const json_value_t *list = screenfile_list(work, root, "sources", SCREENBLOCK_SOURCES);
    const json_value_t *join = screenfile_get(root, "join");
    size_t count = json_len(list);
    if (json_type(list) != JSON_ARRAY) screenfile_say(work, "sources", "is a list of at most three.");
    face_source *sources = screenfile_room(work, SCREENBLOCK_SOURCES * sizeof *sources, _Alignof(face_source));
    if (sources == NULL) return;
    for (size_t index = 0; index < count; index++) {
        screenfile_at(work, "sources", index);
        sources_one(work, json_at(list, index), join != NULL, &sources[index]);
    }
    screenfile_at(work, "", 0);
    sources_extras(work, sources, count, join != NULL);
    sources_join(work, join, block);
    block->drawn.sources = count == 0 ? NULL : sources;
    block->drawn.source_count = core_at_most_u8(count, SCREENBLOCK_SOURCES);
    block->row.reads = core_at_most_u8(count, SCREENBLOCK_SOURCES);
}
